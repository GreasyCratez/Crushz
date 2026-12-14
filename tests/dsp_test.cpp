// dsp_test.cpp - Crushz engine tests. Built and run by tools/run_tests.py (exit code = number of failures).
//
// SPDX-License-Identifier: MIT

#include "crushz_engine.h"
#include "crushz_map.h"
#include "crushz_params.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <memory>
#include <random>
#include <vector>

using namespace crz;

static int gFail = 0;
static void check(bool ok, const char* what)
{
    std::printf("%s  %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++gFail;
}

constexpr float FS = 48000.0f;

static std::vector<float> defaults()
{
    std::vector<float> v(kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[(size_t)i] = kDef[i];
    return v;
}

static void sawIn(std::vector<float>& L, std::vector<float>& R, int n, float amp = 0.5f)
{
    L.resize((size_t)n); R.resize((size_t)n);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / (double)FS;
        double s = 0.0;
        for (double f : { 110.0, 138.6, 164.8 }) s += 2.0 * std::fmod(t * f, 1.0) - 1.0;
        L[(size_t)i] = (float)(amp * s / 3.0);
        R[(size_t)i] = (float)(amp * s / 3.0 * 0.9);
    }
}

static void sineIn(std::vector<float>& L, std::vector<float>& R, int n, float f, float amp = 0.5f)
{
    L.resize((size_t)n); R.resize((size_t)n);
    for (int i = 0; i < n; ++i) L[(size_t)i] = R[(size_t)i] = amp * (float)std::sin(2.0 * 3.14159265358979 * f * i / FS);
}

static void render(const std::vector<float>& v, const std::vector<float>& inL, const std::vector<float>& inR,
                   std::vector<float>& oL, std::vector<float>& oR, int block = 128)
{
    auto e = std::make_unique<Engine>();
    e->prepare(FS);
    const int n = (int)inL.size();
    oL.assign((size_t)n, 0.0f); oR.assign((size_t)n, 0.0f);
    const Settings s = toSettings(v.data());
    for (int i = 0; i < n; i += block)
    {
        const int m = std::min(block, n - i);
        e->set(s);
        e->process(inL.data() + i, inR.data() + i, oL.data() + i, oR.data() + i, m);
    }
}

static double rms(const std::vector<float>& x, size_t a, size_t b)
{
    double s = 0.0;
    for (size_t i = a; i < b && i < x.size(); ++i) s += (double)x[i] * x[i];
    return std::sqrt(s / std::max<size_t>(1, b - a));
}
static double peak(const std::vector<float>& x)
{
    double p = 0.0;
    for (float s : x) p = std::max(p, (double)std::fabs(s));
    return p;
}
static bool finite(const std::vector<float>& x)
{
    for (float s : x) if (!std::isfinite(s)) return false;
    return true;
}
static double db(double x) { return 20.0 * std::log10(x + 1e-12); }

// magnitude of a tone's fundamental / total: DFT at f over whole cycles of the last part
static double bin(const std::vector<float>& x, double f, size_t a, size_t b)
{
    double re = 0, im = 0;
    for (size_t i = a; i < b; ++i) { const double w = 2.0 * 3.14159265358979 * f * (double)i / FS; re += x[i] * std::cos(w); im += x[i] * std::sin(w); }
    return 2.0 * std::sqrt(re * re + im * im) / (double)(b - a);
}

static double thd(const std::vector<float>& x, double f)
{
    const size_t a = 24000, b = x.size();
    const double fund = bin(x, f, a, b);
    double h = 0.0;
    for (int k = 2; k <= 9; ++k) { const double m = bin(x, f * k, a, b); h += m * m; }
    return std::sqrt(h) / std::max(1e-9, fund);
}


static std::vector<float> patch(int i) { std::vector<float> v(kNumParams); patchValues(i, v.data()); return v; }

// a drum loop stand-in: a kick every half second, noise snares between, the two sides a little different
static void drumsIn(std::vector<float>& L, std::vector<float>& R, int n)
{
    L.resize((size_t)n); R.resize((size_t)n);
    std::mt19937 g(3);
    std::uniform_real_distribution<float> u(-1.0f, 1.0f);
    for (int i = 0; i < n; ++i)
    {
        const double t = i / (double)FS, tb = std::fmod(t, 0.5), ts = std::fmod(t + 0.25, 0.5);
        const double k = 0.6 * std::sin(6.2832 * (50 * tb + 6 * (1 - std::exp(-30 * tb)))) * std::exp(-9 * tb);
        const double e = 0.3 * std::exp(-22 * ts);
        L[(size_t)i] = (float)(k + e * u(g)); R[(size_t)i] = (float)(k + e * u(g));
    }
}

static void testBypass()
{
    std::vector<float> L, R, oL, oR;
    sawIn(L, R, 48000);
    auto v = patch(6); v[kMaster] = 0;
    render(v, L, R, oL, oR);
    check(oL == L && oR == R, "MASTER off is bit-exact dry");
    v = patch(6); v[kMix] = 0;
    render(v, L, R, oL, oR, 100);
    bool same = true;
    for (size_t i = kDelay; i < L.size(); ++i) same = same && std::fabs(oL[i] - L[i - kDelay]) < 1e-6f;
    check(same, "MIX 0 is the dry signal, 12 samples late");
    v = patch(0); v[kDistOn] = v[kFiltOn] = v[kCompOn] = 0; v[kVolume] = 100;
    for (auto& x : L) x *= 0.5f;
    render(v, L, R, oL, oR);
    double worst = 0;
    const float g = volumeGain(1.0f);
    for (size_t i = 4800; i < L.size(); ++i) worst = std::max(worst, (double)std::fabs(oL[i] - g * L[i - kDelay]));
    check(worst < 1e-5, "all three modules off: only VOLUME is left");
}

static void testBendOff()
{
    std::vector<float> L, R, aL, aR, bL, bR, cL, cR;
    drumsIn(L, R, 48000);
    std::mt19937 rng(7);
    bool off = true, zero = true, differs = true;
    for (int p : { 0, 1, 3, 6, 8, 15, 19 })
    {
        auto a = patch(p), b = a, c = a;
        for (int k = kBFold; k <= kBHum; ++k) b[(size_t)k] = (float)(rng() % 101);
        b[kBOrder] = (float)(rng() % 3);
        c[kBend] = 1;
        render(a, L, R, aL, aR); render(b, L, R, bL, bR); render(c, L, R, cL, cR);
        off = off && aL == bL && aR == bR; zero = zero && aL == cL && aR == cR;
    }
    check(off, "Bend Off: bit-identical whatever the bend knobs say");
    check(zero, "Bend On with every bend at zero: bit-identical to stock");
    for (int k = kBFold; k <= kBOrder; ++k)
    {
        auto a = patch(2), b = a;
        a[kBend] = b[kBend] = 1; b[(size_t)k] = k == kBOrder ? 1.0f : 100.0f;
        render(a, L, R, aL, aR); render(b, L, R, bL, bR);
        double d = 0; for (size_t i = 0; i < aL.size(); ++i) d += std::fabs(aL[i] - bL[i]);
        if (d / (double)aL.size() < 0.002) { differs = false; std::printf("      bend %d does too little (%.5f)\n", k - kBFold, d / (double)aL.size()); }
    }
    check(differs, "every bend is heard");
    auto a = patch(27); a[kBSqueal] = a[kBRattle] = a[kBFold] = 100;
    for (size_t i = 24000; i < L.size(); ++i) L[i] = R[i] = 0.0f;
    L.resize(48000 * 6, 0.0f); R.resize(48000 * 6, 0.0f);
    render(a, L, R, aL, aR);
    const double tail = peak(std::vector<float>(aL.end() - 24000, aL.end()));
    std::printf("      5 s after the input stops, bends full up: peak %.6f\n", tail);
    check(tail < 0.003, "Squeal + Rattle at full die away when the input stops");
}

static void testDist()
{
    std::vector<float> L, R, oL, oR;
    auto base = patch(0); base[kCompOn] = base[kFiltOn] = 0; base[kTube] = base[kMech] = 0; base[kVolume] = 100;
    sineIn(L, R, 48000, 440.0f, 0.3f);
    render(base, L, R, oL, oR);
    std::printf("      THD, 440 Hz at -10 dBFS: both knobs 0: %.4f %%\n", 100 * thd(oL, 440));
    check(thd(oL, 440) < 0.0005, "TUBE 0 and MECH 0: clean");
    for (int which : { kTube, kMech })
    {
        double last = 0; bool up = true;
        std::printf("      %s:", which == kTube ? "TUBE" : "MECH");
        for (int a : { 10, 30, 60, 100 })
        {
            auto v = base; v[(size_t)which] = (float)a;
            render(v, L, R, oL, oR);
            const double t = thd(oL, 440), h2 = bin(oL, 880, 24000, 48000) / bin(oL, 440, 24000, 48000), h3 = bin(oL, 1320, 24000, 48000) / bin(oL, 440, 24000, 48000);
            std::printf("  %d%%: thd %.1f%% (h2 %.1f%% h3 %.1f%%)", a, 100 * t, 100 * h2, 100 * h3);
            up = up && t > last; last = t;
            if (a == 60) check(which == kTube ? h2 > 0.02 : h2 < 0.002, which == kTube ? "TUBE has even harmonics" : "MECH is odd harmonics only");
        }
        std::printf("\n");
        check(up && last > 0.2, which == kTube ? "TUBE: more knob, more harmonics" : "MECH: more knob, more harmonics");
    }
    // folded harmonics of a loud 5 kHz tone (the 5th harmonic at 25 kHz would fold to 23 kHz, the 7th to 13 kHz)
    sineIn(L, R, 48000, 5000.0f, 0.5f);
    auto v = base; v[kTube] = 100; v[kMech] = 100;
    render(v, L, R, oL, oR);
    const double f = bin(oL, 5000, 24000, 48000), a13 = bin(oL, 13000, 24000, 48000), a8 = bin(oL, 8000, 24000, 48000);
    std::printf("      5 kHz, both at 100 %%: aliases at 13 kHz %.0f dB, 8 kHz %.0f dB\n", db(a13 / f), db(a8 / f));
    check(db(a13 / f) < -30 && db(a8 / f) < -30, "4x oversampling: aliases 30 dB down even on a near-square 5 kHz tone");
    // LOW KEEP
    sineIn(L, R, 48000, 50.0f, 0.5f);
    v = base; v[kMech] = 60; render(v, L, R, oL, oR); const double t0 = thd(oL, 50);
    v[kLowKeep] = 100; render(v, L, R, oL, oR); const double t1 = thd(oL, 50);
    std::printf("      50 Hz through MECH 60 %%: thd %.1f %%, with LOW KEEP %.1f %%\n", 100 * t0, 100 * t1);
    check(t1 < 0.5 * t0, "LOW KEEP cleans the lows");
}

static void testFilter()
{
    std::vector<float> L, R, oL, oR;
    auto v = patch(0); v[kDistOn] = v[kCompOn] = 0; v[kVolume] = 100;
    const double g0 = volumeGain(1.0f);
    auto gain = [&](double f) { sineIn(L, R, 24000, (float)f, 0.05f); render(v, L, R, oL, oR); return db(bin(oL, f, 12000, 24000) / 0.05 / g0); };
    v[kCutoff] = 50; const double fc = cutoffHz(0.5f);
    const double a = gain(fc), b = gain(fc * 8), c = gain(100);
    v[kRes] = 100; const double r = gain(fc);
    v[kRes] = 0; v[kCutoff] = 100; const double open = gain(10000);
    std::printf("      cutoff 50 %% = %.0f Hz: %.1f dB there, %.1f dB three octaves up, %.1f dB at 100 Hz; RES 100 %%: %+.1f dB; open: %.1f dB at 10 kHz\n", fc, a, b, c, r, open);
    check(std::fabs(a + 3) < 0.6 && b < -33 && std::fabs(c) < 0.5 && r > 14 && r < 18 && open > -1.0, "2-pole low-pass: -3 dB at the cutoff, 12 dB / octave, RES up to +17 dB, open at 100 %");
}

static void testComp()
{
    std::vector<float> L, R, oL, oR;
    auto v = patch(0); v[kDistOn] = v[kFiltOn] = 0; v[kVolume] = 100; v[kAmount] = 80;
    bool ok = true;
    for (int ph = 0; ph < 2; ++ph)
    {
        v[kPhat] = (float)ph;
        double o[3]; int i = 0;
        for (float a : { 0.03f, 0.3f, 0.9f }) { sineIn(L, R, 96000, 1000.0f, a); render(v, L, R, oL, oR); o[i++] = db(rms(oL, 72000, 96000)); }
        std::printf("      AMOUNT 80 %%, PHAT %s: in -30 / -10 / -1 dBFS -> out %.1f / %.1f / %.1f dB rms\n", ph ? "on" : "off", o[0], o[1], o[2]);
        ok = ok && o[2] - o[1] < 2.5 && o[1] - o[0] < 14 && o[1] > o[0];
    }
    check(ok, "compressor: quiet comes up, loud meets a ceiling");
    v[kAmount] = 0; v[kPhat] = 0; sineIn(L, R, 48000, 1000.0f, 0.5f); render(v, L, R, oL, oR);
    check(std::fabs(db(rms(oL, 24000, 48000) / rms(L, 24000, 48000) / volumeGain(1.0f))) < 0.05, "AMOUNT 0, PHAT off: no compression");
    // PHAT lifts the lows of a drum loop
    drumsIn(L, R, 96000);
    v[kAmount] = 80; double low[2];
    for (int ph = 0; ph < 2; ++ph) { v[kPhat] = (float)ph; render(v, L, R, oL, oR); Svf f; const SvfC c = svfC(FS, 120, 0.7071f); double lo = 0; for (float x : oL) { const float y = f.low(x, c.a1, c.a2, c.a3); lo += y * y; } low[ph] = 10 * std::log10(lo); }
    std::printf("      drums: PHAT adds %+.1f dB below 120 Hz\n", low[1] - low[0]);
    check(low[1] - low[0] > 1.5, "PHAT: more low end");
}

static void testPrograms()
{
    int i = 0;
    for (const ProgDef& d : programs())
    {
        double lv[3], pk = 0; bool fin = true;
        for (int s = 0; s < 3; ++s)
        {
            std::vector<float> L, R, oL, oR;
            if (s == 0) sawIn(L, R, 96000); else if (s == 1) drumsIn(L, R, 96000); else { sawIn(L, R, 96000, 0.15f); }
            render(patch(i), L, R, oL, oR);
            fin = fin && finite(oL) && finite(oR);
            pk = std::max(pk, std::max(peak(oL), peak(oR)));
            lv[s] = db(rms(oL, 4800, 96000) / rms(L, 4800, 96000));
        }
        char msg[160];
        const double m = 0.5 * (lv[0] + lv[1]);
        std::snprintf(msg, sizeof msg, "%2d %-17s saws %+5.1f  drums %+5.1f  quiet saws %+5.1f dB, peak %.2f", i, d.name, lv[0], lv[1], lv[2], pk);
        check(fin && pk < 0.97 && m > -5.0 && m < 4.0, msg);
        ++i;
    }
    check(programs().size() > (size_t)kNumOriginal + 1, "the original bank is complete");
}

static void testRandomize()
{
    std::mt19937 g(11);
    std::uniform_real_distribution<float> u(0.0f, 1.0f);
    std::vector<float> L, R, oL, oR;
    drumsIn(L, R, 24000);
    const double in = rms(L, 2400, 24000);
    double lo = 99, hi = -99; bool ok = true;
    for (int k = 0; k < 300; ++k)
    {
        auto v = patch(0);
        randomize(v.data(), [&] { return u(g); });
        render(v, L, R, oL, oR);
        const double d = db(rms(oL, 2400, 24000) / in);
        lo = std::min(lo, d); hi = std::max(hi, d); ok = ok && finite(oL);
    }
    std::printf("      300 throws of RANDOMIZE on drums: %.1f .. %+.1f dB\n", lo, hi);
    check(ok && lo > -8 && hi < 8, "RANDOMIZE: never silent, never a jump scare");
    auto v = patch(3); v[kFiltOn] = 0; const auto w = v;
    randomize(v.data(), [&] { return u(g); });
    check(v[kCutoff] == w[kCutoff] && v[kRes] == w[kRes] && v[kTube] != w[kTube], "RANDOMIZE leaves a module that is off alone");
}

static void testFuzz()
{
    for (float fs : { 44100.0f, 48000.0f, 96000.0f })
    {
        std::mt19937 rng(1234);
        auto e = std::make_unique<Engine>();
        e->prepare(fs);
        std::vector<float> L, R;
        sawIn(L, R, 12 * 48000, 1.0f);
        std::vector<float> oL(L.size()), oR(R.size());
        auto v = defaults();
        size_t i = 0; double pk = 0; bool fin = true;
        while (i < L.size())
        {
            const int m = std::min<int>(1 + (int)(rng() % 512), (int)(L.size() - i));
            for (int k = 1; k < kNumParams; ++k)
            {
                if (rng() % 6 != 0) continue;
                if (k == kBOrder) v[(size_t)k] = (float)(rng() % 3);
                else if (k == kDistOn || k == kFiltOn || k == kPhat || k == kCompOn || k == kMaster || k == kBend) v[(size_t)k] = (float)(rng() % 2);
                else if (k == kInput) v[(size_t)k] = (float)(rng() % 25) - 12.0f;
                else if (k == kWidth) v[(size_t)k] = (float)(rng() % 201);
                else v[(size_t)k] = (float)(rng() % 101);
            }
            e->set(toSettings(v.data()));
            e->process(L.data() + i, R.data() + i, oL.data() + i, oR.data() + i, m);
            i += (size_t)m;
        }
        fin = finite(oL) && finite(oR); pk = std::max(peak(oL), peak(oR));
        char msg[120];
        std::snprintf(msg, sizeof msg, "fuzz at %.1f kHz, blocks of 1..512: finite, peak %.2f", fs / 1000, pk);
        check(fin && pk <= 2.0, msg);
    }
}

// The sanitizer build (tools/check_linux.sh) runs several times slower; the 5 % limit is for the normal build.
#if defined(__SANITIZE_ADDRESS__)
static const double kCpuSlack = 10.0;
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
static const double kCpuSlack = 10.0;
#else
static const double kCpuSlack = 1.0;
#endif
#else
static const double kCpuSlack = 1.0;
#endif

static void testCpu()
{
    std::vector<float> L, R, oL, oR;
    sawIn(L, R, 20 * 48000);
    for (int bent = 0; bent < 2; ++bent)
    {
        auto v = patch(6);
        if (bent) { v[kBend] = 1; for (int k = kBFold; k <= kBHum; ++k) v[(size_t)k] = 60; v[kLowKeep] = 50; }
        const auto t0 = std::chrono::steady_clock::now();
        render(v, L, R, oL, oR);
        const double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("      CPU %s: %.2f %% of a core on this PC (%.0f x real time)\n", bent ? "every bend on" : "stock", 100 * sec / 20, 20 / sec);
        check(sec < 1.0 * kCpuSlack, "CPU: under 5 % of a PC core (50 % in the sanitizer build)");
    }
}

int main()
{
    testBypass(); testBendOff(); testDist(); testFilter(); testComp(); testPrograms(); testRandomize(); testFuzz(); testCpu();
    std::printf("\n%s: %d failure(s)\n", gFail ? "FAILED" : "ALL PASS", gFail);
    return gFail;
}
