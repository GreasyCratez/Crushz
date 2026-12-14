// crushz_engine.h - Crushz DSP: tube + mech distortion -> resonant low-pass -> one-knob compressor -> master, modelled on
// the behaviour a well-known free "colouring" multi-effect describes in its manual. Original code; the curves and ranges
// are our own reading, set so that the original's factory patches (exact knob values) land at sensible levels.
//
// SPDX-License-Identifier: MIT
//
// Signal flow (stereo in / out; the wet path is 12 samples late, the dry half of MIX is delayed to match):
//   in -> INPUT trim
//      -> DISTORTION  4x oversampled: TUBE (soft, lopsided: even and odd harmonics, 0..20 dB of drive)
//                                  -> MECH (hard clip that folds back a little when pushed, 0..36 dB) -> DC blocker
//                     -> LOW KEEP (ours): the sound below ~150 Hz goes round the two clippers
//      -> FILTER      2-pole resonant low-pass, 40 Hz .. 20 kHz, Q 0.7 .. 7
//      -> COMPRESSOR  soft limiting into a ceiling with built-in make-up gain; linked stereo.
//                     PHAT off: slow and smooth. PHAT on: fast, lets the lows through the detector, lifts them, clips softly
//      -> WIDTH (ours) -> VOLUME -> soft ceiling -> MIX (dry / wet) -> LEVEL (ours)
//   out = MASTER crossfade (4 ms) between the dry input and the effect; bit-exact dry once it is off.
// BENT: six bends and a switch that rewires the order of the modules, all gated by the Bend master, with their own random
// generator: with Bend Off the output is bit-identical whatever they say.
//
// Realtime: nothing is allocated in process(). The work is done in slices of 16 samples; every pow / tan / sin sits in the
// control step between slices, and per-sample work is multiplies, adds and square roots.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace crz {

constexpr float kPi = 3.14159265358979f;
constexpr int kBlk = 16;                 // slice length
constexpr int kOs = 4;                   // oversampling of the distortion
constexpr int kTaps = 12 * kOs + 1;      // the interpolation / decimation filter, at the 4x rate
constexpr int kDelay = 12;               // its round trip in samples at the base rate

inline float clamp01(float v) { return v < 0.0f ? 0.0f : (v > 1.0f ? 1.0f : v); }
inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float dbGain(float db) { return std::pow(10.0f, db / 20.0f); }

// --- voicing: the numbers that set how loud the modules are, fitted so the original's factory patches, at their
// own VOLUME settings, sit near bypass level (docs/DESIGN.md, "Levels"; tests may override them)
#ifndef CRZ_TUNE
inline float kVolumeTop() { return 0.75f; }
inline float kPushDb() { return 18.0f; }
inline float kCeiling() { return 0.45f; }
inline float kVolumeExp() { return 1.1f; }
inline float kTubeDb() { return 20.0f; }
#endif

// --- parameter maps (shared by the plugin's value text, the tests and - as a mirror - the skin's pictures) -----------
inline float tubeDb(float a) { return kTubeDb() * a; }
inline float mechDb(float a) { return 36.0f * a; }
inline float distTrimDb(float tube, float mech) { return -9.0f * tube - 6.0f * mech; }       // part of the drive is taken back after it
inline float headroomOf(float a) { const float q = 1.0f - a, q2 = q * q, q4 = q2 * q2; return 1.0f + 7.0f * q4 * q4; }   // little drive = lots of room
inline float cutoffHz(float v) { return 40.0f * std::pow(500.0f, clamp01(v)); }        // 40 Hz .. 20 kHz
inline float resQ(float v) { return 0.7071f * std::pow(10.0f, clamp01(v)); }            // 0.7 .. 7
inline float volumeGain(float v) { v = clamp01(v); return v <= 0.0f ? 0.0f : kVolumeTop() * std::pow(v, kVolumeExp()); }
inline float clipTube(float u) { return u / std::sqrt(1.0f + u * u); }
inline float clipMech(float u)
{
    const float u2 = u * u;
    const float hard = u / std::sqrt(std::sqrt(1.0f + u2 * u2));
    return hard * (1.0f - 0.35f * u2 / (u2 + 9.0f));                                     // pushed hard, the top folds back
}

struct Settings
{
    float level = 0;                                      // dB
    float tube = 0, mech = 0, cutoff = 1, res = 0, amount = 0, volume = 0.8f, mix = 1;   // 0..1
    bool distOn = true, filtOn = true, compOn = true, phat = false, master = true;
    float input = 0, lowKeep = 0, width = 1;              // dB, 0..1, 0..2
    bool bend = false;
    float bFold = 0, bSputter = 0, bSqueal = 0, bRattle = 0, bGravel = 0, bHum = 0;      // 0..1
    int bOrder = 0;                                       // 0 stock, 1 compressor first, 2 filter first
};

// coefficients of a TPT state-variable filter
struct SvfC { float a1 = 1, a2 = 0, a3 = 0, k = 1.4142f; };
// a TPT state-variable filter: stable while its cutoff moves
struct Svf
{
    float s1 = 0, s2 = 0;
    inline float low(float x, float a1, float a2, float a3, float* band = nullptr)
    {
        const float v3 = x - s2;
        const float v1 = a1 * s1 + a2 * v3;
        const float v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * v1 - s1; s2 = 2.0f * v2 - s2;
        if (band) *band = v1;
        return v2;
    }
    inline float split(float x, const SvfC& c, float& high)      // low-pass, and the high-pass that goes with it
    {
        float band = 0.0f;
        const float lo = low(x, c.a1, c.a2, c.a3, &band);
        high = x - c.k * band - lo;
        return lo;
    }
};
inline SvfC svfC(float fs, float f, float q)
{
    SvfC c;
    const float g = std::tan(kPi * clampf(f, 10.0f, 0.45f * fs) / fs);
    c.k = 1.0f / q; c.a1 = 1.0f / (1.0f + g * (g + c.k)); c.a2 = g * c.a1; c.a3 = g * c.a2;
    return c;
}

class Engine
{
public:
    void prepare(float fs)
    {
        fs_ = fs > 8000.0f ? fs : 48000.0f;
        // windowed sinc (Kaiser, beta 5), cutoff 0.46 fs at the 4x rate
        auto i0 = [](double x) { double s = 1, t = 1; for (int k = 1; k < 24; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; } return s; };
        double sum = 0, h[kTaps];
        const int mid = (kTaps - 1) / 2;
        for (int i = 0; i < kTaps; ++i)
        {
            const double n = i - mid, fc = 0.46 / kOs;
            const double sinc = n == 0 ? 2 * fc : std::sin(2 * 3.14159265358979 * fc * n) / (3.14159265358979 * n);
            const double r = n / (mid + 1.0);
            h[i] = sinc * i0(5.0 * std::sqrt(1 - r * r)) / i0(5.0);
            sum += h[i];
        }
        for (int i = 0; i < kTaps; ++i) fir_[i] = (float)(h[i] / sum);
        auto coef = [&](float sec) { return 1.0f - std::exp(-1.0f / (sec * fs_)); };
        attS_ = coef(0.004f); relS_ = coef(0.160f);       // PHAT off: smooth
        attP_ = coef(0.0006f); relP_ = coef(0.055f);      // PHAT on: fast and loud
        sputA_ = coef(0.003f); sputR_ = coef(0.110f);
        envA_ = coef(0.002f); envR_ = coef(0.080f);
        dcR_ = 1.0f - 2.0f * kPi * 8.0f / fs_;
        low_ = svfC(fs_, 150.0f, 0.7071f);
        detHp_ = 1.0f / (1.0f + 2.0f * kPi * 140.0f / fs_);
        shelfA_ = 1.0f - std::exp(-2.0f * kPi * 95.0f / fs_);
        rampN_ = std::max(1, (int)(0.004f * fs_));
        reset();
    }

    void reset()
    {
        for (Chan& c : ch_) c = Chan();
        env_ = 0; humPh_ = 0; rng_ = 0x2545F491u; first_ = true;
        engage_ = s_.master ? 1.0f : 0.0f;
    }

    void set(const Settings& s) { s_ = s; if (first_) engage_ = s.master ? 1.0f : 0.0f; }

    void process(const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        for (int i = 0; i < n; i += kBlk) slice(inL + i, inR + i, outL + i, outR + i, std::min(kBlk, n - i));
    }

private:
    struct Chan
    {
        float up[12 + kBlk] = {};                // distortion input history, base rate
        float down[kTaps - 1 + kBlk * kOs] = {}; // distortion output history, 4x rate
        float clean[kDelay + kBlk] = {};         // the distortion's own clean path (module off, LOW KEEP)
        float dry[kDelay + kBlk] = {};           // the dry half of MIX
        float dcX = 0, dcY = 0, bias = 0;
        float lows[kDelay + kBlk] = {};          // the lows LOW KEEP sends round the clippers
        Svf x1, x2, x3, filt, ring;
        float hpX = 0, hpY = 0, shelf = 0, env = 0;
        float plate[512] = {}; int plateW = 0;
    };
    struct Sm { float tube = 0, mech = 0, cut = 1, res = 0, amt = 0, phat = 0, vol = 0, mix = 1, inp = 1, low = 0, wid = 1, lvl = 1, dOn = 1, fOn = 1, cOn = 1; };

    float rnd() { rng_ ^= rng_ << 13; rng_ ^= rng_ >> 17; rng_ ^= rng_ << 5; return (float)(rng_ >> 8) * (1.0f / 8388608.0f) - 1.0f; }

    void control()
    {
        auto sl = [&](float& cur, float tgt, float a = 0.25f) { cur += (tgt - cur) * (first_ ? 1.0f : a); if (std::fabs(tgt - cur) < 1e-5f) cur = tgt; };
        sl(m_.tube, clamp01(s_.tube)); sl(m_.mech, clamp01(s_.mech));
        sl(m_.amt, clamp01(s_.amount)); sl(m_.phat, s_.phat ? 1.0f : 0.0f, 0.12f);
        sl(m_.vol, volumeGain(s_.volume)); sl(m_.mix, clamp01(s_.mix));
        sl(m_.inp, dbGain(s_.input)); sl(m_.low, clamp01(s_.lowKeep)); sl(m_.wid, clampf(s_.width, 0.0f, 2.0f));
        sl(m_.lvl, dbGain(s_.level));
        sl(m_.dOn, s_.distOn ? 1.0f : 0.0f, 0.12f); sl(m_.fOn, s_.filtOn ? 1.0f : 0.0f, 0.12f); sl(m_.cOn, s_.compOn ? 1.0f : 0.0f, 0.12f);
        const float c0 = m_.cut, r0 = m_.res;
        sl(m_.cut, clamp01(s_.cutoff)); sl(m_.res, clamp01(s_.res));
        if (first_ || m_.cut != c0 || m_.res != r0)
        {
            filt_ = svfC(fs_, cutoffHz(m_.cut), resQ(m_.res));
            ring_ = svfC(fs_, clampf(cutoffHz(m_.cut), 300.0f, 3200.0f), 60.0f);
        }
        gT_ = dbGain(tubeDb(m_.tube)); sT_ = headroomOf(m_.tube);
        gM_ = dbGain(mechDb(m_.mech)); sM_ = headroomOf(m_.mech);
        trim_ = dbGain(distTrimDb(m_.tube, m_.mech));
        biasT_ = 0.42f * m_.tube; biasOut_ = clipTube(biasT_);
        push_ = dbGain(kPushDb() * m_.amt);
        knee_ = std::sqrt(m_.amt) / kCeiling();
        first_ = false;
    }

    // ---- the three modules, each working on a slice of both channels ------------------------------------------------
    void distortion(float* b[2], int n)
    {
        const bool bend = s_.bend;
        for (int c = 0; c < 2; ++c)
        {
            Chan& k = ch_[c];
            float* x = b[c];
            const bool keep = m_.low > 0.0f;
            for (int i = 0; i < n; ++i)
            {
                float lo = 0.0f, hi = x[i];
                if (keep)
                {   // a 24 dB / octave crossover: the kept lows never meet the clippers
                    float h1, h2, l1 = k.x1.split(x[i], low_, h1);
                    k.x2.split(h1, low_, h2);
                    lo = m_.low * k.x3.low(l1, low_.a1, low_.a2, low_.a3);
                    hi += m_.low * (h2 - hi);
                }
                k.clean[kDelay + i] = x[i]; k.lows[kDelay + i] = lo;
                k.up[12 + i] = hi;
            }
            if (m_.dOn > 0.0f)
            {
                float* w = k.down + kTaps - 1;
                const bool tubeOn = m_.tube > 0.0f || (bend && (s_.bGravel > 0.0f || s_.bSputter > 0.0f));
                for (int i = 0; i < n; ++i)
                {
                    float bias = biasT_, duck = 1.0f;
                    if (bend)
                    {
                        const float a = std::fabs(x[i]);
                        k.env += (a > k.env ? envA_ : envR_) * (a - k.env);
                        if (s_.bGravel > 0.0f) bias += s_.bGravel * 0.9f * rnd() * std::min(1.0f, k.env * 4.0f);
                        if (s_.bSputter > 0.0f)
                        {   // a coupling cap that charges on a hit and shuts the stage until it drains
                            const float t = std::max(0.0f, a * gT_ - 0.5f);
                            k.bias += (t > k.bias ? sputA_ : sputR_) * (std::min(t, 2.0f) - k.bias);
                            const float th = s_.bSputter * 0.45f * k.bias;
                            duck = k.env / (k.env + 0.08f * th + 1e-9f);
                            bias -= s_.bSputter * 1.2f * k.bias;
                        }
                    }
                    const float* h = k.up + i;                           // h[12] is the newest sample
                    for (int p = 0; p < kOs; ++p)
                    {
                        float u = 0.0f;
                        for (int j = 0; j < 12; ++j) u += fir_[p + kOs * j] * h[12 - j];
                        if (p == 0) u += fir_[48] * h[0];
                        u *= (float)kOs;
                        if (tubeOn) u = sT_ * (clipTube(u * gT_ / sT_ + bias) - biasOut_);
                        if (bend && s_.bFold > 0.0f)
                        {   // the clipper's diodes swapped for a folder: the wave turns back on itself, up to three times
                            const float g = 1.0f + 4.0f * s_.bFold;
                            float f = u * g * 0.5f + 0.5f; f -= std::floor(f * 0.5f) * 2.0f;
                            f = (f > 1.0f ? 2.0f - f : f) * 2.0f - 1.0f;
                            u += s_.bFold * (f - u);
                        }
                        if (m_.mech > 0.0f) u = sM_ * clipMech(u * gM_ / sM_);
                        w[i * kOs + p] = u * duck;
                    }
                }
                for (int i = 0; i < n; ++i)
                {
                    const float* q = k.down + i * kOs;                   // the filter is symmetric: no need to turn it round
                    float y = 0.0f;
                    for (int j = 0; j < kTaps; ++j) y += fir_[j] * q[j];
                    y *= trim_;
                    const float z = y - k.dcX + dcR_ * k.dcY;            // DC blocker
                    k.dcX = y; k.dcY = z;
                    y = z;
                    const float cl = k.clean[i];
                    y += k.lows[i];
                    x[i] = m_.dOn >= 1.0f ? y : cl + m_.dOn * (y - cl);
                }
                for (int j = 0; j < kTaps - 1; ++j) k.down[j] = k.down[j + n * kOs];
            }
            else
                for (int i = 0; i < n; ++i) x[i] = k.clean[i];
            for (int j = 0; j < 12; ++j) k.up[j] = k.up[j + n];
            for (int j = 0; j < kDelay; ++j) { k.clean[j] = k.clean[j + n]; k.lows[j] = k.lows[j + n]; }
        }
    }

    void filter(float* b[2], int n)
    {
        for (int c = 0; c < 2; ++c)
        {
            Chan& k = ch_[c];
            for (int i = 0; i < n; ++i)
            {
                const float x = b[c][i];
                float y = k.filt.low(x, filt_.a1, filt_.a2, filt_.a3);
                if (s_.bend && s_.bSqueal > 0.0f)
                {   // the filter's output clipped back to its input: it rings at the cutoff long after each hit
                    float band = 0.0f;
                    k.ring.low(x, ring_.a1, ring_.a2, ring_.a3, &band);
                    const float r = band * 1.6f * s_.bSqueal;
                    y += r / std::sqrt(1.0f + 4.0f * r * r);
                }
                b[c][i] = x + m_.fOn * (y - x);
            }
        }
    }

    void compressor(float* b[2], int n)
    {
        const float att = attS_ + m_.phat * (attP_ - attS_), rel = relS_ + m_.phat * (relP_ - relS_);
        const float lift = 0.55f * m_.phat * std::min(1.0f, 4.0f * m_.amt);
        float hum = 0.0f, dHum = 0.0f;
        if (s_.bend && s_.bHum > 0.0f)
        {   // supply ripple on the gain cell: the level wobbles at twice the mains
            const float h0 = std::sin(2.0f * kPi * humPh_);
            humPh_ += 120.0f * (float)n / fs_; humPh_ -= std::floor(humPh_);
            hum = h0; dHum = (std::sin(2.0f * kPi * humPh_) - h0) / (float)n;
        }
        for (int i = 0; i < n; ++i)
        {
            float a = 0.0f, d = 0.0f;
            for (int c = 0; c < 2; ++c)
            {
                Chan& k = ch_[c];
                const float x = b[c][i];
                const float h = detHp_ * (k.hpY + x - k.hpX); k.hpX = x; k.hpY = h;
                a = std::max(a, std::fabs(x)); d = std::max(d, std::fabs(h));
            }
            a += m_.phat * 0.6f * (d - a);                                // PHAT: the detector mostly ignores the lows
            env_ += (a > env_ ? att : rel) * (a - env_);
            const float t = push_ * env_ * knee_;
            float g = push_ / std::sqrt(1.0f + t * t);                    // soft limiting: tends to a fixed ceiling
            if (s_.bend && s_.bHum > 0.0f) { g *= 1.0f + 0.75f * s_.bHum * hum; hum += dHum; }
            for (int c = 0; c < 2; ++c)
            {
                Chan& k = ch_[c];
                const float x = b[c][i];
                float y = x * g;
                if (m_.phat > 0.0f)
                {
                    k.shelf += shelfA_ * (y - k.shelf);
                    const float f = y + lift * k.shelf;
                    const float e = f / std::sqrt(1.0f + m_.phat * 0.9f * m_.amt * f * f);      // the colour it adds
                    y += m_.phat * (e - y);
                }
                b[c][i] = x + m_.cOn * (y - x);
            }
        }
    }

    void slice(const float* inL, const float* inR, float* outL, float* outR, int n)
    {
        control();
        float w[2][kBlk], d0[2][kBlk];
        float* b[2] = { w[0], w[1] };
        const float* in[2] = { inL, inR };
        float* out[2] = { outL, outR };
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float x = std::isfinite(in[c][i]) ? in[c][i] : 0.0f;
                d0[c][i] = in[c][i];
                ch_[c].dry[kDelay + i] = x;
                w[c][i] = x * m_.inp;
            }
        const int order = s_.bend ? s_.bOrder : 0;
        if (order == 1) { compressor(b, n); distortion(b, n); filter(b, n); }
        else if (order == 2) { filter(b, n); distortion(b, n); compressor(b, n); }
        else { distortion(b, n); filter(b, n); compressor(b, n); }

        if (s_.bend && s_.bRattle > 0.0f)
            for (int c = 0; c < 2; ++c)
            {   // a loose panel: a short, clipped echo that only buzzes when the sound is loud enough to shake it
                Chan& k = ch_[c];
                const int len = std::min(500, (int)(fs_ * (c ? 0.0047f : 0.0041f)));
                for (int i = 0; i < n; ++i)
                {
                    const float p = k.plate[(k.plateW - len + 1024) & 511];
                    const float drive = w[c][i] + 0.72f * p;
                    const float over = std::max(0.0f, std::fabs(drive) - 0.12f);
                    const float q = drive >= 0.0f ? over : -over;
                    k.plate[k.plateW] = q / std::sqrt(1.0f + 9.0f * q * q);
                    k.plateW = (k.plateW + 1) & 511;
                    w[c][i] += s_.bRattle * 1.1f * p;
                }
            }

        const float tgt = s_.master ? 1.0f : 0.0f;
        for (int i = 0; i < n; ++i)
        {
            float l = w[0][i], r = w[1][i];
            if (m_.wid != 1.0f) { const float mid = 0.5f * (l + r), sd = 0.5f * (l - r) * m_.wid; l = mid + sd; r = mid - sd; }
            if (engage_ < tgt) engage_ = std::min(tgt, engage_ + 1.0f / (float)rampN_);
            else if (engage_ > tgt) engage_ = std::max(tgt, engage_ - 1.0f / (float)rampN_);
            const float wet[2] = { l, r };
            for (int c = 0; c < 2; ++c)
            {
                float y = wet[c] * m_.vol;
                const float a = std::fabs(y);
                if (a > 0.6f) { const float o = (a - 0.6f) / 0.28f; y = (y > 0 ? 1.0f : -1.0f) * (0.6f + 0.28f * o / std::sqrt(1.0f + o * o)); }   // never over 0.88
                const float dr = ch_[c].dry[i];
                y = m_.mix >= 1.0f ? y : dr + (y - dr) * m_.mix;
                y *= m_.lvl;
                if (!std::isfinite(y)) { ch_[c] = Chan(); env_ = 0.0f; y = 0.0f; }
                out[c][i] = engage_ >= 1.0f ? y : (engage_ <= 0.0f ? d0[c][i] : d0[c][i] + (y - d0[c][i]) * engage_);
            }
        }
        for (Chan& k : ch_) for (int j = 0; j < kDelay; ++j) k.dry[j] = k.dry[j + n];
    }

    float fs_ = 48000.0f;
    Settings s_;
    Sm m_;
    Chan ch_[2];
    SvfC filt_, ring_, low_;
    float fir_[kTaps] = {};
    float gT_ = 1, sT_ = 8, gM_ = 1, sM_ = 8, biasT_ = 0, biasOut_ = 0, trim_ = 1, push_ = 1, knee_ = 0;
    float attS_ = 0, relS_ = 0, attP_ = 0, relP_ = 0, sputA_ = 0, sputR_ = 0, envA_ = 0, envR_ = 0, dcR_ = 0.999f, detHp_ = 1, shelfA_ = 0;
    float env_ = 0, humPh_ = 0, engage_ = 1;
    int rampN_ = 192;
    bool first_ = true;
    uint32_t rng_ = 0x2545F491u;
};

}  // namespace crz
