// crushz_map.h - parameter defaults, the plain-value -> engine Settings map and the factory patches.
//
// SPDX-License-Identifier: MIT
//
// Shared by the plugin and tests/dsp_test.cpp, so the tests render exactly the patches the user gets.

#pragma once

#include "crushz_engine.h"
#include "crushz_params.h"

#include <cmath>
#include <initializer_list>

namespace crz {

// Plain defaults, in parameter order (knobs in %, trims in dB, choices = index, switches 0/1).
constexpr float kDef[kNumParams] = {
    0,                        // Level: 0 dB
    45, 0, 1,                 // Tube, Mech, Distortion on
    100, 0, 1,                // Cutoff open, Res, Filter on
    40, 0, 1,                 // Amount, Phat, Compressor on
    72, 100, 1,               // Volume, Mix, Master on
    0, 0, 100,                // Input 0 dB, Low Keep off, Width 100 %
    0, 0, 0, 0,               // Patch, Prev, Next, Randomize
    0, 0, 0, 0, 0, 0, 0, 0,   // BENT
};

inline Settings toSettings(const float* v)
{
    auto on = [&](int k) { return v[k] >= 0.5f; };
    auto pc = [&](int k) { return clamp01(v[k] * 0.01f); };
    Settings s;
    s.level = v[kLevel];
    s.tube = pc(kTube); s.mech = pc(kMech); s.distOn = on(kDistOn);
    s.cutoff = pc(kCutoff); s.res = pc(kRes); s.filtOn = on(kFiltOn);
    s.amount = pc(kAmount); s.phat = on(kPhat); s.compOn = on(kCompOn);
    s.volume = pc(kVolume); s.mix = pc(kMix); s.master = on(kMaster);
    s.input = v[kInput]; s.lowKeep = pc(kLowKeep); s.width = v[kWidth] * 0.01f;
    s.bend = on(kBend);
    s.bFold = pc(kBFold); s.bSputter = pc(kBSputter); s.bSqueal = pc(kBSqueal);
    s.bRattle = pc(kBRattle); s.bGravel = pc(kBGravel); s.bHum = pc(kBHum);
    s.bOrder = std::clamp((int)std::lround(v[kBOrder]), 0, 2);
    return s;
}

// One factory patch. The first twelve numbers are the original panel: distortion on / mech / tube, filter on / cutoff /
// res, compressor on / amount / phat, mix, volume (all in %). `kv` adds our own controls and the bends.
struct KV { int p; float v; };
struct ProgDef
{
    const char* name;
    float dOn, mech, tube, fOn, cut, res, cOn, amt, phat, mix, vol;
    std::initializer_list<KV> kv;
};

constexpr int kNumOriginal = 20;                 // patches 1..20 are the original's factory bank

inline const std::initializer_list<ProgDef>& programs()
{
    static const std::initializer_list<ProgDef> p = {
        { "Init",            1, 0, 45,          1, 100, 0,        1, 40, 0,     100, 72,   {} },
        // --- the original's factory bank, knob for knob, in its own order -------------------------------------------------
        { "Annihilate",      1, 0, 34,          0, 35, 5,         1, 90.5f, 1,  100, 78,    {} },
        { "American Crunch", 1, 28, 100,        1, 100, 47.5f,    1, 81.5f, 1,  100, 65.5f, {} },
        { "American HiGain", 1, 100, 100,       1, 44.5f, 72.5f,  1, 81.5f, 1,  100, 60.5f, {} },
        { "British Clean",   1, 5, 7.5f,        1, 100, 0,        1, 71, 0,     100, 84,    {} },
        { "British Crunch",  1, 28, 100,        1, 100, 5,        1, 81.5f, 1,  100, 64.5f, {} },
        { "British HiGain",  1, 100, 100,       1, 100, 100,      1, 100, 1,    100, 64,    {} },
        { "Bass Maker",      1, 2, 62.5f,       1, 17, 12.5f,     1, 72.5f, 1,  100, 77.5f, {} },
        { "Clean Rainbow",   0, 2, 0,           1, 82.5f, 100,    1, 91, 0,     100, 70,    {} },
        { "Tube Warmth",     1, 0, 37,          1, 100, 19,       0, 0, 0,      100, 100,   {} },
        { "Dark Crunch",     1, 89.5f, 0,       1, 94.5f, 17,     1, 91, 0,     100, 61.5f, {} },
        { "Destroyer",       1, 80, 94,         1, 58, 100,       1, 91, 1,     100, 60,    {} },
        { "Ultra Phat",      1, 18, 98.5f,      0, 100, 17.5f,    1, 67, 0,     100, 66.5f, {} },
        { "Distort",         1, 100, 100,       1, 69, 100,       1, 91, 1,     100, 59.5f, {} },
        { "Dream",           0, 2, 0,           1, 76.5f, 93.5f,  1, 91, 0,     100, 65,    {} },
        { "More Beef",       1, 0, 20,          0, 50, 0,         1, 78, 0,     100, 76,    {} },
        { "Sustain Row",     1, 44, 58,         1, 61.5f, 93.5f,  0, 91, 0,     100, 70,    {} },
        { "Fuzz Filter",     1, 20.5f, 76,      1, 43, 38,        1, 43.3f, 1,  27, 100,    {} },
        { "Subtle Master",   1, 0, 10.5f,       1, 100, 9.5f,     1, 10, 0,     100, 100,   {} },
        { "You Were Warned", 1, 94, 96.5f,      1, 71, 34.5f,     1, 39, 1,     68.5f, 64.5f, {} },
        { "Turn It To 11",   1, 100, 100,       1, 69.5f, 100,    1, 100, 1,    100, 55.5f, {} },
        // --- ours -----------------------------------------------------------------------------------------------------------
        { "Drum Glue",       1, 8, 26,          1, 100, 0,        1, 62, 1,     62, 80,    { { kLowKeep, 40 } } },
        { "808 Growl",       1, 42, 60,         1, 78, 10,        1, 45, 1,     100, 56,   { { kLowKeep, 100 } } },
        { "Lofi Loop",       1, 22, 48,         1, 66, 22,        1, 58, 0,     100, 64,   { { kWidth, 60 } } },
        { "Wide Smash",      1, 12, 55,         1, 92, 20,        1, 84, 1,     48, 74,    { { kWidth, 170 }, { kLowKeep, 60 } } },
        { "Bent: Origami",   1, 0, 35,          1, 82, 20,        1, 60, 0,     100, 66,   { { kBend, 1 }, { kBFold, 70 }, { kBGravel, 20 } } },
        { "Bent: Dying Cap", 1, 20, 80,         1, 88, 10,        1, 50, 1,     100, 62,   { { kBend, 1 }, { kBSputter, 85 } } },
        { "Bent: Tin Roof",  1, 10, 40,         1, 90, 0,         1, 55, 0,     100, 66,   { { kBend, 1 }, { kBRattle, 75 }, { kBHum, 25 } } },
        { "Bent: Kettle",    1, 30, 50,         1, 70, 40,        1, 70, 1,     100, 36,   { { kBend, 1 }, { kBSqueal, 70 }, { kBOrder, 1 } } },
    };
    return p;
}

// a patch as plain parameter values, in parameter order
inline void patchValues(int index, float* v)
{
    const ProgDef& d = *(programs().begin() + std::clamp(index, 0, (int)programs().size() - 1));
    for (int i = 0; i < kNumParams; ++i) v[i] = kDef[i];
    v[kDistOn] = d.dOn; v[kMech] = d.mech; v[kTube] = d.tube;
    v[kFiltOn] = d.fOn; v[kCutoff] = d.cut; v[kRes] = d.res;
    v[kCompOn] = d.cOn; v[kAmount] = d.amt; v[kPhat] = d.phat;
    v[kMix] = d.mix; v[kVolume] = d.vol;
    for (const KV& x : d.kv) v[x.p] = x.v;
    v[kPatch] = (float)index;
}

// RANDOMIZE, like the original's: new values for every module that is switched on, none for one that is off, steered
// away from settings that make no sound (a closed filter, no mix) and with VOLUME following the drive. r() gives 0..1.
template <class Rand>
inline void randomize(float* v, Rand&& r)
{
    float heat = 0.0f;
    if (v[kDistOn] >= 0.5f)
    {
        v[kTube] = 100.0f * r(); v[kMech] = r() < 0.35f ? 0.0f : 100.0f * r() * r();
        heat += 0.18f * v[kTube] + 0.10f * v[kMech];
    }
    if (v[kFiltOn] >= 0.5f)
    {
        v[kCutoff] = r() < 0.3f ? 100.0f : 38.0f + 62.0f * r();
        v[kRes] = 95.0f * r() * r();
    }
    if (v[kCompOn] >= 0.5f) { v[kAmount] = 100.0f * r(); v[kPhat] = r() < 0.5f ? 1.0f : 0.0f; heat += 0.36f * v[kAmount] + 4.0f * v[kPhat]; }
    if (v[kMaster] >= 0.5f) { v[kVolume] = 90.0f - heat; v[kMix] = r() < 0.6f ? 100.0f : 45.0f + 55.0f * r(); }
}

}  // namespace crz
