// Crushz.cpp - Crushz: two distortions, a resonant low-pass and a one-knob compressor in one box, an insert effect for
// standalone MPCs, modelled on a much-loved free "colouring" multi-effect of the 2000s - its factory patches included.
//
// SPDX-License-Identifier: MIT
//
// The DSP lives in src/crushz_engine.h (signal flow in its header), the parameter list in src/crushz_params.h, the
// defaults / settings map / factory patches / RANDOMIZE in src/crushz_map.h (shared with the tests). This file feeds the
// engine, formats the values for the screen and runs the panel's patch window.
//
// The patch window: PATCH says which factory patch is loaded and loads one when it moves; < > and RANDOMIZE are one-shot
// keys. All four write other parameters, so:
//   * the work is done at the start of a block on the audio thread, and the host is then told every parameter once (the
//     same short burst gc_preset_report.h sends after a pick in the MPC's PRESET menu);
//   * a project load also moves PATCH. The SDK calls reset() right after a load, and a moved PATCH only counts once it has
//     stood still for kSettle samples with no reset: so a load never overwrites the knobs it has just restored;
//   * the keys let go by themselves (value 0), and the host's echo of our report writes back the same values: no loop.
//
// Threads (the MoodRing 0.1.3 way): no threads of our own; prepare() / reset() can arrive on the UI thread while
// process() runs, so they only raise a flag. MIDI: effects get none on the MPC.

#include "mpc_plugin.h"
#include "gc_preset_report.h"   // the MPC's knobs follow a preset pick
#include "crushz_engine.h"
#include "crushz_map.h"
#include "crushz_params.h"

#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace crz;

class Crushz : public mpc::Plugin
{
public:
    Crushz() : mpc::Plugin(makeInfo())
    {
        using namespace mpc;
        auto knob = [&](const char* id, const char* name, int i) { addParam(floatParam(id, name, 0.0f, 100.0f, kDef[i], "%", 1)); };
        auto sw = [&](const char* id, const char* name, int i) { addParam(boolParam(id, name, kDef[i] >= 0.5f)); };
        auto key = [&](const char* id, const char* name) { Param p = boolParam(id, name, false); p.automatable = false; addParam(p); };
        addParam(floatParam("level", "Level", -12.0f, 12.0f, kDef[kLevel], "dB", 1));
        // the panel
        knob("tube", "Tube", kTube);
        knob("mech", "Mech", kMech);
        sw("dist_on", "Dist On", kDistOn);
        knob("cutoff", "Cutoff", kCutoff);
        knob("res", "Res", kRes);
        sw("filt_on", "Filter On", kFiltOn);
        knob("amount", "Amount", kAmount);
        sw("phat", "Phat", kPhat);
        sw("comp_on", "Comp On", kCompOn);
        knob("volume", "Volume", kVolume);
        knob("mix", "Mix", kMix);
        sw("master", "Master On", kMaster);
        // ours
        addParam(floatParam("input", "Input", -12.0f, 12.0f, kDef[kInput], "dB", 1));
        knob("low_keep", "Low Keep", kLowKeep);
        addParam(floatParam("width", "Width", 0.0f, 200.0f, kDef[kWidth], "%", 0));
        // the patch window
        std::vector<std::string> names;
        for (const ProgDef& d : programs()) names.push_back(d.name);
        { Param p = choiceParam("patch", "Patch", names, 0); p.automatable = false; addParam(p); }
        key("patch_prev", "Patch Prev");
        key("patch_next", "Patch Next");
        key("randomize", "Randomize");
        // BENT page: circuit bends. Plugin-only; inert while Bend is down.
        knob("b_fold", "Fold", kBFold);             // the clipper turned into a wave folder
        knob("b_sputter", "Sputter", kBSputter);    // a coupling cap that chokes after every hit
        knob("b_squeal", "Squeal", kBSqueal);       // filter output clipped back to its input
        knob("b_rattle", "Rattle", kBRattle);       // a loose panel buzzing along
        knob("b_gravel", "Gravel", kBGravel);       // a dirty bias pot
        knob("b_hum", "Hum", kBHum);                // mains ripple on the gain cell
        addParam(choiceParam("b_order", "Order", { "Stock", "Comp 1st", "Filt 1st" }, 0));
        addParam(boolParam("b_bend", "Bend", false));                              // the master toggle: down = stock
        if (numParams() != kNumParams) mpc::log("Crushz: parameter count mismatch");

        float v[kNumParams];
        for (int i = 0; i < (int)programs().size(); ++i)
        {
            patchValues(i, v);
            addProgram((programs().begin() + i)->name, std::vector<float>(v, v + kNumParams));
        }
        rng_ = (uint32_t)std::chrono::steady_clock::now().time_since_epoch().count() | 1u;
    }

    void prepare(double sampleRate, int /*maxBlockSize*/) override
    {
        pendingFs_.store(sampleRate > 1000.0 ? sampleRate : 48000.0, std::memory_order_release);
        resetPending_.store(true, std::memory_order_release);
    }

    void reset() override { resetPending_.store(true, std::memory_order_release); }

    void process(mpc::ProcessContext& ctx) override
    {
        const double newFs = pendingFs_.exchange(0.0, std::memory_order_acq_rel);
        if (newFs > 0.0) engine_.prepare((float)newFs);
        if (resetPending_.exchange(false, std::memory_order_acq_rel))
        {
            engine_.reset();
            loaded_ = seen_ = getInt(kPatch);          // a load (or a start): the knobs are right as they are
            still_ = 0;
        }
        patchWindow(ctx.numFrames);

        float v[kNumParams];
        for (int i = 0; i < kNumParams; ++i) v[i] = get(i);
        engine_.set(toSettings(v));

        const float* inL = ctx.inputs[0];
        const float* inR = ctx.numInputs > 1 ? ctx.inputs[1] : ctx.inputs[0];
        float* outL = ctx.outputs[0];
        float* outR = ctx.numOutputs > 1 ? ctx.outputs[1] : ctx.outputs[0];
        engine_.process(inL, inR, outL, outR, ctx.numFrames);
    }

    bool formatValue(int index, float v, std::string& out) override
    {
        char buf[40];
        switch (index)
        {
            case kLevel: case kInput: std::snprintf(buf, sizeof buf, "%+.1f dB", (double)v); break;
            case kTube: case kMech: case kRes: case kAmount: case kMix: case kLowKeep: case kWidth:
                std::snprintf(buf, sizeof buf, "%d %%", (int)std::lround(v)); break;
            case kCutoff:
            {
                const float hz = cutoffHz(v * 0.01f);
                if (hz >= 1000.0f) std::snprintf(buf, sizeof buf, "%.1f kHz", (double)hz / 1000.0);
                else std::snprintf(buf, sizeof buf, "%d Hz", (int)std::lround(hz));
                break;
            }
            case kVolume:
                if (v < 0.5f) { out = "Off"; return true; }
                std::snprintf(buf, sizeof buf, "%+.1f dB", 20.0 * std::log10((double)volumeGain(v * 0.01f))); break;
            case kBFold: case kBSputter: case kBSqueal: case kBRattle: case kBGravel: case kBHum:
                if (v < 0.5f) { out = "Off"; return true; }
                std::snprintf(buf, sizeof buf, "%d %%", (int)std::lround(v)); break;
            default: return false;
        }
        out = buf;
        return true;
    }

private:
    static constexpr int kSettle = 1024;               // ~20 ms: a moved PATCH must stand still this long

    static mpc::PluginInfo makeInfo()
    {
        mpc::PluginInfo i;
        i.name = "Crushz";
        i.vendor = "GreasyCratez";
        i.uniqueId = MPC_FOURCC('C', 'r', 's', 'z');   // == "uid" in plugin.json
        i.version = 100;
        i.isInstrument = false;
        i.numInputs = 2;
        i.numOutputs = 2;
        i.sendsMidi = false;
        i.wantsMidi = false;
        i.tailSamples = 0;
        return i;
    }

    float rnd() { rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5; return (float)(rng_ >> 8) * (1.0f / 16777216.0f); }

    void patchWindow(int frames)
    {
        const int n = (int)programs().size();
        int want = getInt(kPatch);
        bool dirty = false;
        float v[kNumParams];
        const bool prev = getBool(kPrev), next = getBool(kNext), dice = getBool(kRandom);
        if (prev || next || dice)
        {
            set(kPrev, 0.0f); set(kNext, 0.0f); set(kRandom, 0.0f);
            dirty = true;
            if (prev != next) { want = (want + (next ? 1 : n - 1)) % n; loaded_ = -1; seen_ = want; still_ = kSettle; }
            if (dice)
            {
                for (int i = 0; i < kNumParams; ++i) v[i] = get(i);
                randomize(v, [this] { return rnd(); });
                for (int i = kTube; i <= kMix; ++i) set(i, v[i]);
            }
        }
        if (want != seen_) { seen_ = want; still_ = 0; }
        else if (want != loaded_)
        {
            still_ += frames;
            if (still_ >= kSettle)
            {
                patchValues(want, v);
                bool same = true;                      // a pick in the PRESET menu has already set (and reports) them
                for (int i = 0; i < kNumParams; ++i) same = same && std::fabs(get(i) - v[i]) < 0.02f;
                if (!same) { for (int i = 0; i < kNumParams; ++i) set(i, v[i]); dirty = true; }
                loaded_ = want;
            }
        }
        if (dirty)
        {
            for (int i = 0; i < kNumParams; ++i) notifyHostParameterChanged(i);
            requestDisplayUpdate();
        }
    }

    crz::Engine engine_;
    std::atomic<double> pendingFs_{ 48000.0 };
    std::atomic<bool> resetPending_{ true };
    int loaded_ = 0, seen_ = 0, still_ = 0;            // audio thread: the patch the knobs came from, the last PATCH seen
    uint32_t rng_ = 1;
};

GC_PLUGIN_ENTRY(Crushz)
