// patch_test.cpp - the panel's patch window against the real plugin class: PATCH, < >, RANDOMIZE, and that a project
// load never has its knobs overwritten by the patch it names. Built and run by tools/run_tests.py.
//
// SPDX-License-Identifier: MIT

#define GC_PLUGIN_ENTRY(x)
#include "Crushz.cpp"

#include <memory>

static int gFail = 0, gAuto = 0;
static void check(bool ok, const char* what) { std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what); if (!ok) ++gFail; }

static VstIntPtr VSTCALLBACK_STUB(AEffect*, VstInt32 op, VstInt32, VstIntPtr, void*, float) { if (op == audioMasterAutomate) ++gAuto; return 0; }

struct Rig
{
    std::unique_ptr<Crushz> p = std::make_unique<Crushz>();
    AEffect fx{};
    float buf[2][128] = {};
    Rig() { p->effect_ = &fx; p->host_ = VSTCALLBACK_STUB; p->prepare(48000, 128); run(4); }
    void run(int blocks)
    {
        for (int i = 0; i < blocks; ++i)
        {
            const float* in[2] = { buf[0], buf[1] }; float* out[2] = { buf[0], buf[1] };
            mpc::ProcessContext c; c.inputs = in; c.outputs = out; c.numInputs = c.numOutputs = 2; c.numFrames = 128; c.sampleRate = 48000;
            p->process(c);
        }
    }
    bool is(int patch) const
    {
        float v[kNumParams]; patchValues(patch, v);
        for (int i = 0; i < kNumParams; ++i) if (std::fabs(p->get(i) - v[i]) > 0.02f) return false;
        return true;
    }
};

int main()
{
    Rig r;
    const int n = (int)programs().size();
    check(r.is(0), "starts on Init");
    r.p->set(kPatch, 6); r.run(2);
    check(!r.is(6), "PATCH has to stand still before it loads");
    gAuto = 0; r.run(10);
    check(r.is(6) && gAuto == kNumParams, "PATCH moved: the patch is loaded and every knob reported once");
    gAuto = 0; r.run(50);
    check(gAuto == 0, "then silence: no report loop");
    r.p->set(kTube, 12); r.run(50);
    check(std::fabs(r.p->get(kTube) - 12) < 0.01f, "a knob turned afterwards stays where it was put");
    r.p->set(kNext, 1); r.run(3);
    check(r.is(7) && !r.p->getBool(kNext), "> loads the next patch at once and lets go");
    r.p->set(kPrev, 1); r.run(3); check(r.is(6), "< goes back");
    r.p->set(kPatch, 0); r.run(12); r.p->set(kPrev, 1); r.run(3); check(r.is(n - 1), "< on the first patch wraps to the last");
    r.p->set(kPatch, 3); r.run(12); r.p->set(kFiltOn, 0); gAuto = 0; r.p->set(kRandom, 1); r.run(2);
    float v[kNumParams]; patchValues(3, v);
    check(!r.p->getBool(kRandom) && gAuto == kNumParams && std::fabs(r.p->get(kTube) - v[kTube]) > 0.01f && std::fabs(r.p->get(kCutoff) - v[kCutoff]) < 0.02f,
          "RANDOMIZE: new values, the filter that is off is left alone, reported, lets go");
    const float t1 = r.p->get(kTube); r.run(60);
    check(r.p->get(kTube) == t1, "the thrown values stay");
    // a project load: the SDK writes every parameter, then calls reset()
    Rig q;
    q.p->set(kPatch, 11); q.run(1); q.p->set(kTube, 33); q.p->set(kVolume, 50); q.p->reset();
    gAuto = 0; q.run(100);
    check(std::fabs(q.p->get(kTube) - 33) < 0.01f && std::fabs(q.p->get(kVolume) - 50) < 0.01f && gAuto == 0, "a project load keeps its own knobs");
    q.p->set(kNext, 1); q.run(3); check(q.is(12), "... and > goes on from the loaded patch");
    std::printf("\n%s: %d failure(s)\n", gFail ? "FAILED" : "ALL PASS", gFail);
    return gFail;
}
