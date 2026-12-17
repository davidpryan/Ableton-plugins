#pragma once
// Console Strip DSP. Header-only and JUCE-free so Tests/engine_test.cpp can drive it directly.
//
// Signal flow (per sample, stereo-linked dynamics):
//   input trim -> [drive, pre] -> gate -> British EQ -> Pultec EQ -> compressor -> [drive, post] -> output
// "Order" can swap the EQ pair and the compressor. Every section crossfades in and out over 10 ms.
#include "Params.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>

namespace cs
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain (float db) { return std::exp (db * 0.11512925465f); }       // ln(10)/20
inline float gainToDb (float g)  { return 8.68588963807f * std::log (std::max (g, 1.0e-9f)); }
inline float msCoef (double ms, double fs) { return (float) std::exp (-1.0 / (std::max (1.0e-3, ms) * 0.001 * fs)); }

// ------------------------------------------------------------------------------------------------
// Biquads (RBJ cookbook designs, transposed direct form II in double precision)
struct BiquadCoefs { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

struct Biquad
{
    BiquadCoefs c;
    double z1 = 0, z2 = 0;
    inline float process (float xf)
    {
        const double x = xf, y = c.b0 * x + z1;
        z1 = c.b1 * x - c.a1 * y + z2;
        z2 = c.b2 * x - c.a2 * y;
        return (float) y;
    }
    void reset() { z1 = z2 = 0; }
};

namespace design
{
inline double clampF (double fs, double f) { return std::min (std::max (f, 5.0), fs * 0.45); }
inline BiquadCoefs norm (double b0, double b1, double b2, double a0, double a1, double a2)
{
    BiquadCoefs c; c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0; c.a1 = a1 / a0; c.a2 = a2 / a0; return c;
}
inline BiquadCoefs peak (double fs, double f, double q, double db)
{
    const double A = std::pow (10.0, db / 40.0), w = 2 * kPi * clampF (fs, f) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
    return norm (1 + al * A, -2 * cs, 1 - al * A, 1 + al / A, -2 * cs, 1 - al / A);
}
inline BiquadCoefs lowShelf (double fs, double f, double q, double db)
{
    const double A = std::pow (10.0, db / 40.0), w = 2 * kPi * clampF (fs, f) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
    const double s = 2 * std::sqrt (A) * al;
    return norm (A * ((A + 1) - (A - 1) * cs + s), 2 * A * ((A - 1) - (A + 1) * cs), A * ((A + 1) - (A - 1) * cs - s),
                 (A + 1) + (A - 1) * cs + s, -2 * ((A - 1) + (A + 1) * cs), (A + 1) + (A - 1) * cs - s);
}
inline BiquadCoefs highShelf (double fs, double f, double q, double db)
{
    const double A = std::pow (10.0, db / 40.0), w = 2 * kPi * clampF (fs, f) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
    const double s = 2 * std::sqrt (A) * al;
    return norm (A * ((A + 1) + (A - 1) * cs + s), -2 * A * ((A - 1) + (A + 1) * cs), A * ((A + 1) + (A - 1) * cs - s),
                 (A + 1) - (A - 1) * cs + s, 2 * ((A - 1) - (A + 1) * cs), (A + 1) - (A - 1) * cs - s);
}
inline BiquadCoefs lowPass (double fs, double f, double q)
{
    const double w = 2 * kPi * clampF (fs, f) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
    return norm ((1 - cs) / 2, 1 - cs, (1 - cs) / 2, 1 + al, -2 * cs, 1 - al);
}
inline BiquadCoefs highPass (double fs, double f, double q)
{
    const double w = 2 * kPi * clampF (fs, f) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
    return norm ((1 + cs) / 2, -(1 + cs), (1 + cs) / 2, 1 + al, -2 * cs, 1 - al);
}
inline BiquadCoefs highPass1 (double fs, double f)
{
    const double K = std::tan (kPi * clampF (fs, f) / fs);
    BiquadCoefs c; c.b0 = 1 / (1 + K); c.b1 = -c.b0; c.b2 = 0; c.a1 = (K - 1) / (K + 1); c.a2 = 0; return c;
}
inline double magDb (const BiquadCoefs& c, double fs, double f)
{
    const double w = 2 * kPi * f / fs;
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = z1 * z1;
    const auto h = (c.b0 + c.b1 * z1 + c.b2 * z2) / (1.0 + c.a1 * z1 + c.a2 * z2);
    return 20 * std::log10 (std::max (1e-12, std::abs (h)));
}
} // namespace design

// ------------------------------------------------------------------------------------------------
// EQ design, shared by the audio path and the editor's curve display.
inline const float kPulLowHz[]   = { 20.f, 30.f, 60.f, 100.f };
inline const float kPulHighHz[]  = { 3000.f, 4000.f, 5000.f, 8000.f, 10000.f, 12000.f, 16000.f };
inline const float kPulAttenHz[] = { 5000.f, 10000.f, 20000.f };

struct EqCoefs
{
    enum { Hp1, Hp2, Lp, Lf, Lmf, Hmf, Hf, NumBrit };
    enum { PLowBoost, PLowAtten, PHighBoost, PHighAtten, NumPul };
    BiquadCoefs brit[NumBrit], pul[NumPul];
    bool hpOn = false, lpOn = false;
};

inline bool hpfOff (float hz) { return hz <= 10.5f; }
inline bool lpfOff (float hz) { return hz >= 21900.f; }

// Black (proportional Q) narrows a band as its gain moves away from zero, as the later British
// console EQs do; Brown keeps Q constant and has gentler shelves.
inline double bandQ (float q, float gainDb, int type)
{
    if (type == 0) return q;
    return q * (0.55 + 0.9 * std::min (1.0f, std::fabs (gainDb) / 15.f));
}

inline void designEq (const Params& p, double fs, EqCoefs& e)
{
    using namespace design;
    e.hpOn = ! hpfOff (p.hpf);
    e.lpOn = ! lpfOff (p.lpf);
    e.brit[EqCoefs::Hp1] = highPass1 (fs, p.hpf);          // 3rd-order Butterworth = 1st order + Q 1 biquad: 18 dB/oct
    e.brit[EqCoefs::Hp2] = highPass (fs, p.hpf, 1.0);
    e.brit[EqCoefs::Lp]  = lowPass (fs, p.lpf, 0.7071);    // 12 dB/oct
    const double shelfQ = p.eqType == 1 ? 0.95 : 0.6;      // Black shelves overshoot a little
    e.brit[EqCoefs::Lf]  = p.lfBell ? peak (fs, p.lfFreq, bandQ (0.8f, p.lfGain, p.eqType), p.lfGain)
                                    : lowShelf (fs, p.lfFreq, shelfQ, p.lfGain);
    e.brit[EqCoefs::Lmf] = peak (fs, p.lmfFreq, bandQ (p.lmfQ, p.lmfGain, p.eqType), p.lmfGain);
    e.brit[EqCoefs::Hmf] = peak (fs, p.hmfFreq, bandQ (p.hmfQ, p.hmfGain, p.eqType), p.hmfGain);
    e.brit[EqCoefs::Hf]  = p.hfBell ? peak (fs, p.hfFreq, bandQ (0.8f, p.hfGain, p.eqType), p.hfGain)
                                    : highShelf (fs, p.hfFreq, shelfQ, p.hfGain);

    // Passive program EQ. Boost and attenuation share one low frequency, but the attenuation shelf
    // turns over higher and more gently, so using both gives the classic low lift with a dip above it.
    const float lf = kPulLowHz[std::min (3, std::max (0, p.pulLowFreq))];
    e.pul[EqCoefs::PLowBoost]  = lowShelf (fs, lf, 0.85, p.pulLowBoost * 1.35);         // up to +13.5 dB
    e.pul[EqCoefs::PLowAtten]  = lowShelf (fs, lf * 2.4, 0.45, -p.pulLowAtten * 1.2);   // up to -12 dB
    const float hf = kPulHighHz[std::min (6, std::max (0, p.pulHighFreq))];
    const double bwQ = 2.2 * std::pow (0.35 / 2.2, p.pulHighBw / 10.0);                 // sharp 2.2 .. broad 0.35
    e.pul[EqCoefs::PHighBoost] = peak (fs, hf, bwQ, p.pulHighBoost * 1.8);              // up to +18 dB
    const float af = kPulAttenHz[std::min (2, std::max (0, p.pulAttenSel))];
    e.pul[EqCoefs::PHighAtten] = highShelf (fs, af, 0.6, -p.pulHighAtten * 1.6);        // up to -16 dB
}

// Combined magnitude of the enabled EQ sections at f (for the editor curve).
inline double eqResponseDb (const EqCoefs& e, const Params& p, double fs, double f)
{
    double db = 0;
    if (p.eqOn)
    {
        if (e.hpOn) db += design::magDb (e.brit[EqCoefs::Hp1], fs, f) + design::magDb (e.brit[EqCoefs::Hp2], fs, f);
        if (e.lpOn) db += design::magDb (e.brit[EqCoefs::Lp], fs, f);
        for (int k = EqCoefs::Lf; k <= EqCoefs::Hf; ++k) db += design::magDb (e.brit[k], fs, f);
    }
    if (p.pulOn)
        for (int k = 0; k < EqCoefs::NumPul; ++k) db += design::magDb (e.pul[k], fs, f);
    return db;
}

// ------------------------------------------------------------------------------------------------
// 2x polyphase IIR half-band (two allpass chains; coefficients by de Soras' elliptic design).
// Zero latency, a little phase shift near the top of the band. Two in series give 4x.
inline void halfbandCoefs (double* coef, int n, double transition)
{
    double k = std::tan ((1 - transition * 2) * kPi / 4); k *= k;
    const double kk = std::pow (1 - k * k, 0.25);
    const double e = 0.5 * (1 - kk) / (1 + kk), e4 = e * e * e * e;
    const double q = e * (1 + e4 * (2 + e4 * (15 + 150 * e4)));
    const int order = n * 2 + 1;
    for (int idx = 0; idx < n; ++idx)
    {
        const int c = idx + 1;
        double acc = 0, t = 0, j = 1; int i = 0;
        do { t = std::pow (q, i * (i + 1)) * std::sin ((i * 2 + 1) * c * kPi / order) * j; acc += t; j = -j; ++i; }
        while (std::fabs (t) > 1e-100 && i < 64);
        const double num = acc * std::pow (q, 0.25);
        acc = 0; j = -1; i = 1;
        do { t = std::pow (q, i * i) * std::cos (i * 2 * c * kPi / order) * j; acc += t; j = -j; ++i; }
        while (std::fabs (t) > 1e-100 && i < 64);
        const double den = acc + 0.5;
        const double ww = num / den, w2 = ww * ww;
        const double x = std::sqrt ((1 - w2 * k) * (1 - w2 / k)) / (1 + w2);
        coef[idx] = (1 - x) / (1 + x);
    }
}

class Halfband
{
public:
    static constexpr int N = 8;
    void setup (double transition) { halfbandCoefs (c, N, transition); reset(); }
    void reset() { for (int i = 0; i < N; ++i) ux[i] = uy[i] = dx[i] = dy[i] = 0; }

    inline void up (float in, float& o0, float& o1)
    {
        double a = in, b = in;
        for (int i = 0; i < N; i += 2)
        {
            const double ta = ux[i], tb = ux[i + 1];
            ux[i] = a; ux[i + 1] = b;
            a = ta + (a - uy[i]) * c[i];
            b = tb + (b - uy[i + 1]) * c[i + 1];
            uy[i] = a; uy[i + 1] = b;
        }
        o0 = (float) a; o1 = (float) b;
    }
    inline float down (float i0, float i1)
    {
        double a = i1, b = i0;
        for (int i = 0; i < N; i += 2)
        {
            const double ta = dx[i], tb = dx[i + 1];
            dx[i] = a; dx[i + 1] = b;
            a = ta + (a - dy[i]) * c[i];
            b = tb + (b - dy[i + 1]) * c[i + 1];
            dy[i] = a; dy[i + 1] = b;
        }
        return (float) (0.5 * (a + b));
    }
private:
    double c[N] {}, ux[N] {}, uy[N] {}, dx[N] {}, dy[N] {};
};

// ------------------------------------------------------------------------------------------------
// Gate / expander, stereo-linked, with a key high-pass and hysteresis.
class Gate
{
public:
    void prepare (double rate) { fs = rate; envRel = msCoef (12.0, fs); lastKey = -1.f; reset(); }
    void reset() { env = 0; grDb = 0; hold = 0; open = false; kl.reset(); kr.reset(); }

    void setup (const Params& p)
    {
        if (p.gateKey != lastKey)
        {
            lastKey = p.gateKey;
            kl.c = kr.c = design::highPass (fs, p.gateKey, 0.7071);
        }
        keyOn = p.gateKey > 21.f;
        aAtk = msCoef (p.gateAtk, fs); aRel = msCoef (p.gateRel, fs);
        holdSamples = (int) (p.gateHold * 0.001 * fs);
        thr = p.gateThr; range = p.gateRange; mode = p.gateMode;
    }

    inline float gain (float l, float r)
    {
        const float a = keyOn ? std::max (std::fabs (kl.process (l)), std::fabs (kr.process (r)))
                              : std::max (std::fabs (l), std::fabs (r));
        env = a > env ? a : env * envRel;
        const float lvl = gainToDb (env);
        float target;
        if (mode == 0)
        {
            if (lvl > thr) { open = true; hold = holdSamples; }
            else if (hold > 0) --hold;
            else if (lvl < thr - 4.f) open = false;          // 4 dB hysteresis
            target = open ? 0.f : range;
        }
        else
        {   // 1:2 downward expansion below threshold, floored at Range
            if (lvl > thr) hold = holdSamples;
            if (hold > 0) { --hold; target = 0.f; }
            else target = std::max (range, std::min (0.f, lvl - thr));
        }
        grDb = target > grDb ? aAtk * grDb + (1 - aAtk) * target : aRel * grDb + (1 - aRel) * target;
        return grDb > -0.001f ? 1.f : dbToGain (grDb);
    }
    float reductionDb() const { return grDb; }   // <= 0

private:
    double fs = 48000;
    Biquad kl, kr;
    float lastKey = -1.f; bool keyOn = false;
    float env = 0, grDb = 0, envRel = 0.99f, aAtk = 0.9f, aRel = 0.99f, thr = -50, range = -60;
    int hold = 0, holdSamples = 0, mode = 0; bool open = false;
};

// ------------------------------------------------------------------------------------------------
// Compressor: VCA bus (feed-forward peak, optional dual-stage auto release), FET (very fast,
// adds odd harmonics as it works) and Opto (RMS detector, soft knee, two-stage program-dependent
// release). Stereo-linked, with a side-chain high-pass.
class Compressor
{
public:
    void prepare (double rate) { fs = rate; lastSc = -1.f; reset(); }
    void reset() { g1 = g2 = ms = mem = 0; sl.reset(); sr.reset(); }

    void setup (const Params& p)
    {
        if (p.compScHp != lastSc) { lastSc = p.compScHp; sl.c = sr.c = design::highPass (fs, p.compScHp, 0.7071); }
        scOn = p.compScHp > 21.f;
        type = p.compType; thr = p.compThr; ratio = std::max (1.f, p.compRatio); autoRel = p.compAuto;
        switch (type)
        {
            case 1:  knee = 2.f;  aA = msCoef (std::min (p.compAtk, 5.f), fs); aR = msCoef (std::max (40.f, p.compRel), fs); break;
            case 2:  knee = 12.f; aA = msCoef (std::max (p.compAtk, 4.f), fs); aR = msCoef (60.0, fs); break;
            default: knee = 4.f;  aA = msCoef (p.compAtk, fs); aR = msCoef (autoRel ? 70.0 : (double) p.compRel, fs); break;
        }
        relMs = p.compRel;
        aSlowA = msCoef (type == 2 ? 0.5 : 300.0, fs);
        aSlowR = msCoef (type == 2 ? relMs * (1.0 + 3.0 * mem) : 1500.0, fs);
        aMem = msCoef (2000.0, fs);
        aRms = msCoef (8.0, fs);
    }

    static float staticGr (float xdb, float thr, float ratio, float knee)
    {
        const float over = xdb - thr, s = 1.f - 1.f / ratio;
        if (2.f * over <= -knee) return 0.f;
        if (2.f * std::fabs (over) < knee) { const float t = over + knee * 0.5f; return s * t * t / (2.f * knee); }
        return s * over;
    }

    inline float gain (float l, float r)   // linear gain to apply
    {
        if (scOn) { l = sl.process (l); r = sr.process (r); }
        const float pk = std::max (std::fabs (l), std::fabs (r));
        float xdb;
        if (type == 2) { ms = aRms * ms + (1 - aRms) * pk * pk; xdb = 4.3429448f * std::log (std::max (ms, 1e-18f)) + 3.01f; }
        else xdb = gainToDb (pk);
        const float tgt = staticGr (xdb, thr, ratio, knee);
        g1 = tgt > g1 ? aA * g1 + (1 - aA) * tgt : aR * g1 + (1 - aR) * tgt;
        float gr = g1;
        if (type == 2)
        {   // opto: half the reduction lets go fast, the other half slowly (slower after long compression)
            g2 = g1 > g2 ? aSlowA * g2 + (1 - aSlowA) * g1 : aSlowR * g2 + (1 - aSlowR) * g1;
            mem = aMem * mem + (1 - aMem) * std::min (1.f, g2 / 12.f);
            gr = 0.5f * (g1 + g2);
        }
        else if (type == 0 && autoRel)
        {   // dual time constant: transients recover in ~70 ms, sustained reduction over ~1.5 s
            g2 = g1 > g2 ? aSlowA * g2 + (1 - aSlowA) * g1 : aSlowR * g2 + (1 - aSlowR) * g1;
            gr = std::max (g1, 0.8f * g2);
        }
        grNow = gr;
        return gr < 0.001f ? 1.f : dbToGain (-gr);
    }
    float reductionDb() const { return grNow; }   // >= 0
    int getType() const { return type; }

private:
    double fs = 48000;
    Biquad sl, sr;
    float lastSc = -1.f; bool scOn = false, autoRel = false;
    int type = 0;
    float thr = -18, ratio = 4, knee = 4, aA = 0.9f, aR = 0.99f, aSlowA = 0.99f, aSlowR = 0.999f, aMem = 0.9999f, aRms = 0.99f;
    double relMs = 150;
    float g1 = 0, g2 = 0, ms = 0, mem = 0, grNow = 0;
};

// ------------------------------------------------------------------------------------------------
// Drive: 4x oversampled saturation. Console = transformer (asymmetric, lows saturate first),
// Tube = triode-style asymmetric (even harmonics), Tape = symmetric with HF pre-emphasis.
class Drive
{
public:
    void prepare (double rate)
    {
        fs = rate;
        for (int c = 0; c < 2; ++c)
        {
            a[c].setup (0.04); b[c].setup (0.2);
            dc[c].c = design::highPass1 (fs, 8.0);
        }
        type = -1;
        reset();
    }
    void reset()
    {
        for (int c = 0; c < 2; ++c) { a[c].reset(); b[c].reset(); pre[c].reset(); post[c].reset(); dc[c].reset(); }
    }
    void setup (const Params& p)
    {
        if (p.driveType != type)
        {
            type = p.driveType;
            for (int c = 0; c < 2; ++c)
            {
                if (type == 0)      { pre[c].c = design::lowShelf (fs, 160.0, 0.6, 4.0);  post[c].c = design::lowShelf (fs, 160.0, 0.6, -4.0); }
                else if (type == 2) { pre[c].c = design::highShelf (fs, 3500.0, 0.6, 5.0); post[c].c = design::highShelf (fs, 3500.0, 0.6, -6.0); }
                else                { pre[c].c = BiquadCoefs(); post[c].c = BiquadCoefs(); }
                pre[c].reset(); post[c].reset();
            }
        }
        pg = dbToGain (p.drive * 24.f);
        bias = type == 0 ? 0.12f : 0.f;
        biasOut = std::tanh (bias);
        // level-match at a -10 dBFS reference so turning Drive up adds density, not just volume
        const float ref = 0.316f;
        inv = ref / std::max (1e-3f, 0.5f * (shape (pg * ref) - shape (-pg * ref)));
    }

    inline float shape (float x) const
    {
        switch (type)
        {
            case 1:  return x >= 0.f ? std::tanh (x) : std::tanh (1.5f * x) * (1.f / 1.5f);   // triode-ish
            case 2:  return std::tanh (x) * (1.f - 0.08f * std::tanh (x * x));               // tape: softer top
            default: return std::tanh (x + bias) - biasOut;                                 // transformer
        }
    }

    inline float process (int ch, float x)
    {
        x = pre[ch].process (x) * pg;
        float u0, u1, v[4];
        a[ch].up (x, u0, u1);
        b[ch].up (u0, v[0], v[1]);
        b[ch].up (u1, v[2], v[3]);
        for (float& s : v) s = shape (s);
        const float d0 = b[ch].down (v[0], v[1]);
        const float d1 = b[ch].down (v[2], v[3]);
        float y = a[ch].down (d0, d1) * inv;
        return dc[ch].process (post[ch].process (y));
    }
private:
    double fs = 48000;
    Halfband a[2], b[2];
    Biquad pre[2], post[2], dc[2];
    int type = -1;
    float pg = 1, inv = 1, bias = 0, biasOut = 0;
};

// ------------------------------------------------------------------------------------------------
struct Meters { float inPeak = 0, outPeak = 0, gateDb = 0, compDb = 0; };

class Strip
{
public:
    static constexpr int kSub = 32;   // coefficient / control update interval

    void prepare (double rate)
    {
        fs = rate;
        gate.prepare (fs); comp.prepare (fs); drive.prepare (fs);
        ramp = (float) (1.0 / (0.010 * fs));
        aSmooth = msCoef (25.0 / kSub, fs);   // per-sub-block smoothing of EQ controls (~25 ms)
        aGain = msCoef (20.0, fs);
        first = true;
        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c) { for (auto& f : brit[c]) f.reset(); for (auto& f : pul[c]) f.reset(); tube[c].reset(); }
        gate.reset(); comp.reset(); drive.reset();
        first = true;
    }

    // L and R are processed in place; R may be null (mono).
    void process (float* L, float* R, int n, const Params& p)
    {
        if (first)
        {
            eqCur = p; snapSections (p);
            gIn = dbToGain (p.inputDb); gOut = dbToGain (p.outputDb);
            gMake = dbToGain (p.compMakeup); mixC = p.compMix;
            designEq (eqCur, fs, coefs); applyCoefs();
            for (int c = 0; c < 2; ++c) tube[c].c = design::highPass1 (fs, 10.0);
            first = false;
        }
        float inPk = 0, outPk = 0, gateMin = 0, compMax = 0;
        const float tIn = dbToGain (p.inputDb), tOut = dbToGain (p.outputDb), tMake = dbToGain (p.compMakeup);
        const bool stereo = R != nullptr;

        for (int start = 0; start < n; start += kSub)
        {
            const int m = std::min (kSub, n - start);
            controlUpdate (p);
            float* l = L + start;
            float* r = stereo ? R + start : nullptr;
            for (int i = 0; i < m; ++i)
            {
                gIn = aGain * gIn + (1 - aGain) * tIn;
                gOut = aGain * gOut + (1 - aGain) * tOut;
                gMake = aGain * gMake + (1 - aGain) * tMake;
                mixC = aGain * mixC + (1 - aGain) * p.compMix;
                stepMix (mGate, p.gateOn); stepMix (mEq, p.eqOn); stepMix (mPul, p.pulOn);
                stepMix (mComp, p.compOn); stepMix (mDrive, p.driveOn);

                float xl = l[i] * gIn, xr = (stereo ? r[i] : l[i]) * gIn;
                if (! std::isfinite (xl)) xl = 0.f;
                if (! std::isfinite (xr)) xr = 0.f;
                inPk = std::max (inPk, std::max (std::fabs (xl), std::fabs (xr)));

                if (p.drivePos == 0) doDrive (xl, xr, stereo);
                if (mGate > 0.f)
                {
                    const float g = gate.gain (xl, xr), gg = 1.f + (g - 1.f) * mGate;
                    xl *= gg; xr *= gg;
                    gateMin = std::min (gateMin, gate.reductionDb() * mGate);
                }
                if (p.order == 0) { doEq (xl, xr, stereo); doComp (xl, xr, compMax); }
                else              { doComp (xl, xr, compMax); doEq (xl, xr, stereo); }
                if (p.drivePos != 0) doDrive (xl, xr, stereo);

                xl *= gOut; xr *= gOut;
                l[i] = xl;
                if (stereo) r[i] = xr;
                outPk = std::max (outPk, std::max (std::fabs (xl), stereo ? std::fabs (xr) : 0.f));
            }
        }
        meters.inPeak = inPk; meters.outPeak = outPk; meters.gateDb = gateMin; meters.compDb = compMax;
    }

    Meters meters;
    const EqCoefs& currentCoefs() const { return coefs; }

private:
    void snapSections (const Params& p)
    {
        mGate = p.gateOn ? 1.f : 0.f; mEq = p.eqOn ? 1.f : 0.f; mPul = p.pulOn ? 1.f : 0.f;
        mComp = p.compOn ? 1.f : 0.f; mDrive = p.driveOn ? 1.f : 0.f;
    }
    inline void stepMix (float& v, bool on)
    {
        if (on) v = std::min (1.f, v + ramp);
        else v = std::max (0.f, v - ramp);
    }

    void controlUpdate (const Params& p)
    {
        // smooth the continuous EQ controls, jump the switches
        bool changed = false;
        auto sm = [&] (float& cur, float tgt, float eps)
        {
            if (cur == tgt) return;
            cur = aSmooth * cur + (1 - aSmooth) * tgt;
            if (std::fabs (cur - tgt) < eps) cur = tgt;
            changed = true;
        };
        sm (eqCur.hpf, p.hpf, 0.05f); sm (eqCur.lpf, p.lpf, 1.f);
        sm (eqCur.lfGain, p.lfGain, 0.005f); sm (eqCur.lfFreq, p.lfFreq, 0.05f);
        sm (eqCur.lmfGain, p.lmfGain, 0.005f); sm (eqCur.lmfFreq, p.lmfFreq, 0.1f); sm (eqCur.lmfQ, p.lmfQ, 0.001f);
        sm (eqCur.hmfGain, p.hmfGain, 0.005f); sm (eqCur.hmfFreq, p.hmfFreq, 0.5f); sm (eqCur.hmfQ, p.hmfQ, 0.001f);
        sm (eqCur.hfGain, p.hfGain, 0.005f); sm (eqCur.hfFreq, p.hfFreq, 1.f);
        sm (eqCur.pulLowBoost, p.pulLowBoost, 0.003f); sm (eqCur.pulLowAtten, p.pulLowAtten, 0.003f);
        sm (eqCur.pulHighBoost, p.pulHighBoost, 0.003f); sm (eqCur.pulHighBw, p.pulHighBw, 0.003f);
        sm (eqCur.pulHighAtten, p.pulHighAtten, 0.003f);
        auto sw = [&] (auto& cur, auto tgt) { if (cur != tgt) { cur = tgt; changed = true; } };
        sw (eqCur.eqType, p.eqType); sw (eqCur.lfBell, p.lfBell); sw (eqCur.hfBell, p.hfBell);
        sw (eqCur.pulLowFreq, p.pulLowFreq); sw (eqCur.pulHighFreq, p.pulHighFreq); sw (eqCur.pulAttenSel, p.pulAttenSel);
        if (changed) { designEq (eqCur, fs, coefs); applyCoefs(); }

        // reset a section's state the moment it is switched on from fully off
        if (p.eqOn && mEq == 0.f)  for (int c = 0; c < 2; ++c) for (auto& f : brit[c]) f.reset();
        if (p.pulOn && mPul == 0.f) for (int c = 0; c < 2; ++c) { for (auto& f : pul[c]) f.reset(); tube[c].reset(); }
        if (p.gateOn && mGate == 0.f) gate.reset();
        if (p.compOn && mComp == 0.f) comp.reset();
        if (p.driveOn && mDrive == 0.f) drive.reset();

        gate.setup (p); comp.setup (p); drive.setup (p);
    }

    void applyCoefs()
    {
        for (int c = 0; c < 2; ++c)
        {
            for (int k = 0; k < EqCoefs::NumBrit; ++k) brit[c][k].c = coefs.brit[k];
            for (int k = 0; k < EqCoefs::NumPul; ++k) pul[c][k].c = coefs.pul[k];
        }
    }

    inline float britChain (int c, float x)
    {
        if (coefs.hpOn) x = brit[c][EqCoefs::Hp2].process (brit[c][EqCoefs::Hp1].process (x));
        for (int k = EqCoefs::Lf; k <= EqCoefs::Hf; ++k) x = brit[c][k].process (x);
        if (coefs.lpOn) x = brit[c][EqCoefs::Lp].process (x);
        return x;
    }
    inline float pulChain (int c, float x)
    {
        for (int k = 0; k < EqCoefs::NumPul; ++k) x = pul[c][k].process (x);
        // tube make-up stage: a touch of asymmetric warmth
        const float y = std::tanh (0.9f * x + 0.06f) * (1.f / 0.9f) - 0.0666f;
        return tube[c].process (y);
    }

    inline void doEq (float& l, float& r, bool stereo)
    {
        if (mEq > 0.f)
        {
            const float wl = britChain (0, l), wr = stereo ? britChain (1, r) : wl;
            l += (wl - l) * mEq; r += (wr - r) * mEq;
        }
        if (mPul > 0.f)
        {
            const float wl = pulChain (0, l), wr = stereo ? pulChain (1, r) : wl;
            l += (wl - l) * mPul; r += (wr - r) * mPul;
        }
    }

    inline void doComp (float& l, float& r, float& compMax)
    {
        if (mComp <= 0.f) return;
        const float g = comp.gain (l, r) * gMake;
        float wl = l * g, wr = r * g;
        if (comp.getType() == 1)
        {   // FET colour grows with gain reduction
            const float d = std::min (1.f, comp.reductionDb() / 18.f) * 0.35f;
            if (d > 0.f)
            {
                wl += d * (std::tanh (1.8f * wl) * (1.f / 1.8f) - wl);
                wr += d * (std::tanh (1.8f * wr) * (1.f / 1.8f) - wr);
            }
        }
        const float ml = l + (wl - l) * mixC, mr = r + (wr - r) * mixC;
        l += (ml - l) * mComp; r += (mr - r) * mComp;
        compMax = std::max (compMax, comp.reductionDb() * mComp);
    }

    inline void doDrive (float& l, float& r, bool stereo)
    {
        if (mDrive <= 0.f) return;
        const float wl = drive.process (0, l), wr = stereo ? drive.process (1, r) : wl;
        l += (wl - l) * mDrive; r += (wr - r) * mDrive;
    }

    double fs = 48000;
    bool first = true;
    Params eqCur;
    EqCoefs coefs;
    Biquad brit[2][EqCoefs::NumBrit], pul[2][EqCoefs::NumPul], tube[2];
    Gate gate; Compressor comp; Drive drive;
    float ramp = 0.002f, aSmooth = 0.5f, aGain = 0.999f;
    float gIn = 1, gOut = 1, gMake = 1, mixC = 1;
    float mGate = 0, mEq = 1, mPul = 0, mComp = 0, mDrive = 0;
};
} // namespace cs
