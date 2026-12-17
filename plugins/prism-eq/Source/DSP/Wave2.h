#pragma once
// Prism EQ wave 2 stage: split transient / tonal EQ, pitch-tracking bands, character curves and the air band.
// Zero latency, no JUCE dependency. Runs after the main EQ engine, before the output gain.
#include "BandDesign.h"
#include <atomic>
#include <cmath>
#include <vector>

namespace prism
{
// ---------------------------------------------------------------- parameter table (shared by Params.cpp, presets and tests)
enum W2Id
{
    AirOn = 0, AirFreq, AirGain, AirColour,
    ChStyle, ChAmount,
    TsOn, TsSens, TsMidF, TsTLo, TsTMid, TsTHi, TsNLo, TsNMid, TsNHi,
    PtOn, PtSpeed, PtMin, PtMax,
    Pt1Mult, Pt1Gain, Pt1Q, Pt2Mult, Pt2Gain, Pt2Q, Pt3Mult, Pt3Gain, Pt3Q, Pt4Mult, Pt4Gain, Pt4Q,
    MkScope, MkDepth, MkBands,
    W2Count
};
constexpr int kPitchBands = 4;
constexpr int kCharStyles = 8;

enum W2Kind { W2Float = 0, W2Bool, W2Choice, W2Int };
enum W2Unit { UnitNone = 0, UnitDb, UnitHz, UnitMs, UnitPct, UnitX, UnitQ };
struct W2Def { const char* id; const char* name; W2Kind kind; float lo, hi, def; W2Unit unit; bool log; };

inline const char* charStyleName (int s)
{
    static const char* n[] = { "Off", "Pultec Lo/Hi", "Neve 1073", "API 550", "SSL Brit", "Baxandall Smile", "Tube Warmth", "Tape Head Bump" };
    return n[std::clamp (s, 0, kCharStyles - 1)];
}

inline const W2Def& w2Def (int i)
{
    static const W2Def d[W2Count] = {
        { "air_on", "Air On", W2Bool, 0, 1, 0, UnitNone, false },
        { "air_freq", "Air Frequency", W2Float, 4000.f, 20000.f, 12000.f, UnitHz, true },
        { "air_gain", "Air Gain", W2Float, -6.f, 15.f, 4.f, UnitDb, false },
        { "air_colour", "Air Colour", W2Float, 0.f, 100.f, 0.f, UnitPct, false },
        { "ch_style", "Character Curve", W2Choice, 0, kCharStyles - 1, 0, UnitNone, false },
        { "ch_amount", "Character Amount", W2Float, 0.f, 150.f, 100.f, UnitPct, false },
        { "ts_on", "Split EQ On", W2Bool, 0, 1, 0, UnitNone, false },
        { "ts_sens", "Split Sensitivity", W2Float, 0.f, 100.f, 50.f, UnitPct, false },
        { "ts_midf", "Split Mid Frequency", W2Float, 300.f, 8000.f, 2000.f, UnitHz, true },
        { "ts_t_lo", "Transient Low", W2Float, -12.f, 12.f, 0.f, UnitDb, false },
        { "ts_t_mid", "Transient Mid", W2Float, -12.f, 12.f, 0.f, UnitDb, false },
        { "ts_t_hi", "Transient High", W2Float, -12.f, 12.f, 0.f, UnitDb, false },
        { "ts_n_lo", "Tonal Low", W2Float, -12.f, 12.f, 0.f, UnitDb, false },
        { "ts_n_mid", "Tonal Mid", W2Float, -12.f, 12.f, 0.f, UnitDb, false },
        { "ts_n_hi", "Tonal High", W2Float, -12.f, 12.f, 0.f, UnitDb, false },
        { "pt_on", "Pitch Bands On", W2Bool, 0, 1, 0, UnitNone, false },
        { "pt_speed", "Pitch Glide", W2Float, 5.f, 500.f, 60.f, UnitMs, true },
        { "pt_min", "Pitch Range Low", W2Float, 40.f, 400.f, 70.f, UnitHz, true },
        { "pt_max", "Pitch Range High", W2Float, 200.f, 1500.f, 800.f, UnitHz, true },
        { "pt1_mult", "Pitch Band 1 Harmonic", W2Float, 0.5f, 8.f, 1.f, UnitX, true },
        { "pt1_gain", "Pitch Band 1 Gain", W2Float, -12.f, 12.f, 0.f, UnitDb, false },
        { "pt1_q", "Pitch Band 1 Q", W2Float, 0.7f, 30.f, 6.f, UnitQ, true },
        { "pt2_mult", "Pitch Band 2 Harmonic", W2Float, 0.5f, 8.f, 2.f, UnitX, true },
        { "pt2_gain", "Pitch Band 2 Gain", W2Float, -12.f, 12.f, 0.f, UnitDb, false },
        { "pt2_q", "Pitch Band 2 Q", W2Float, 0.7f, 30.f, 6.f, UnitQ, true },
        { "pt3_mult", "Pitch Band 3 Harmonic", W2Float, 0.5f, 8.f, 3.f, UnitX, true },
        { "pt3_gain", "Pitch Band 3 Gain", W2Float, -12.f, 12.f, 0.f, UnitDb, false },
        { "pt3_q", "Pitch Band 3 Q", W2Float, 0.7f, 30.f, 6.f, UnitQ, true },
        { "pt4_mult", "Pitch Band 4 Harmonic", W2Float, 0.5f, 8.f, 4.f, UnitX, true },
        { "pt4_gain", "Pitch Band 4 Gain", W2Float, -12.f, 12.f, 0.f, UnitDb, false },
        { "pt4_q", "Pitch Band 4 Q", W2Float, 0.7f, 30.f, 6.f, UnitQ, true },
        { "mk_scope", "Masking Scope", W2Choice, 0, 1, 1, UnitNone, false },
        { "mk_depth", "Masking Cut Depth", W2Float, 1.f, 12.f, 6.f, UnitDb, false },
        { "mk_bands", "Masking Cut Bands", W2Int, 1.f, 6.f, 4.f, UnitNone, false },
    };
    return d[std::clamp (i, 0, (int) W2Count - 1)];
}

struct Wave2Params
{
    bool airOn = false;
    float airFreq = 12000.f, airGain = 4.f, airColour = 0.f;     // colour 0..1
    int chStyle = 0;
    float chAmount = 1.f;                                         // 0..1.5
    bool tsOn = false;
    float tsSens = 0.5f, tsMidF = 2000.f;
    float tsT[3] { 0, 0, 0 }, tsN[3] { 0, 0, 0 };                 // dB: low shelf / mid bell / high shelf
    bool ptOn = false;
    float ptSpeed = 60.f, ptMin = 70.f, ptMax = 800.f;
    struct PB { float mult = 1.f, gain = 0.f, q = 6.f; } pb[kPitchBands];
    Wave2Params() { pb[0].mult = 1.f; pb[1].mult = 2.f; pb[2].mult = 3.f; pb[3].mult = 4.f; }
};

// raw[] holds the real parameter values indexed by W2Id (bool/choice as 0/1/index)
inline void fillWave2 (const float* v, Wave2Params& p)
{
    p.airOn = v[AirOn] > 0.5f; p.airFreq = v[AirFreq]; p.airGain = v[AirGain]; p.airColour = v[AirColour] * 0.01f;
    p.chStyle = std::clamp ((int) v[ChStyle], 0, kCharStyles - 1); p.chAmount = v[ChAmount] * 0.01f;
    p.tsOn = v[TsOn] > 0.5f; p.tsSens = v[TsSens] * 0.01f; p.tsMidF = v[TsMidF];
    p.tsT[0] = v[TsTLo]; p.tsT[1] = v[TsTMid]; p.tsT[2] = v[TsTHi];
    p.tsN[0] = v[TsNLo]; p.tsN[1] = v[TsNMid]; p.tsN[2] = v[TsNHi];
    p.ptOn = v[PtOn] > 0.5f; p.ptSpeed = v[PtSpeed]; p.ptMin = v[PtMin]; p.ptMax = std::max (v[PtMax], v[PtMin] + 20.f);
    for (int i = 0; i < kPitchBands; ++i) { p.pb[i].mult = v[Pt1Mult + 3 * i]; p.pb[i].gain = v[Pt1Mult + 3 * i + 1]; p.pb[i].q = v[Pt1Mult + 3 * i + 2]; }
}

// ---------------------------------------------------------------- RBJ designs
inline Biquad rbjNorm (double b0, double b1, double b2, double a0, double a1, double a2)
{
    const double i = 1.0 / a0;
    return { b0 * i, b1 * i, b2 * i, a1 * i, a2 * i };
}
inline Biquad rbjBell (double fs, double f, double gDb, double q)
{
    f = std::clamp (f, 10.0, 0.45 * fs);
    const double A = std::pow (10.0, gDb / 40.0), w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2.0 * std::max (0.05, q));
    return rbjNorm (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
}
inline Biquad rbjLowShelf (double fs, double f, double gDb, double q)
{
    f = std::clamp (f, 10.0, 0.45 * fs);
    const double A = std::pow (10.0, gDb / 40.0), w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2.0 * std::max (0.1, q)), s = 2.0 * std::sqrt (A) * al;
    return rbjNorm (A * ((A + 1) - (A - 1) * c + s), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - s),
                    (A + 1) + (A - 1) * c + s, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - s);
}
inline Biquad rbjHighShelf (double fs, double f, double gDb, double q)
{
    f = std::clamp (f, 10.0, 0.45 * fs);
    const double A = std::pow (10.0, gDb / 40.0), w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2.0 * std::max (0.1, q)), s = 2.0 * std::sqrt (A) * al;
    return rbjNorm (A * ((A + 1) + (A - 1) * c + s), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - s),
                    (A + 1) - (A - 1) * c + s, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - s);
}
inline Biquad rbjHighPass (double fs, double f, double q)
{
    f = std::clamp (f, 10.0, 0.45 * fs);
    const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2.0 * q);
    return rbjNorm ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
}

// ---------------------------------------------------------------- character curves
struct CharSection { int kind; double f, g, q; };      // kind 0 bell, 1 low shelf, 2 high shelf
constexpr int kMaxCharSections = 4;
// fills up to kMaxCharSections sections for the style at 100 % amount, returns the count
inline int characterSections (int style, CharSection* s)
{
    switch (style)
    {
        case 1: s[0] = { 1, 80, 5.0, 0.55 }; s[1] = { 0, 250, -3.5, 0.8 }; s[2] = { 0, 8000, 4.5, 0.8 }; s[3] = { 2, 16000, -2.5, 0.7 }; return 4;   // Pultec: low boost with a dip above it, HF lift and a gentle top roll-off
        case 2: s[0] = { 1, 110, 3.0, 0.6 }; s[1] = { 0, 3200, 2.0, 0.7 }; s[2] = { 2, 12000, 3.0, 0.7 }; return 3;
        case 3: s[0] = { 0, 100, 3.0, 1.4 }; s[1] = { 0, 3000, 2.5, 1.8 }; s[2] = { 0, 10000, 2.0, 1.2 }; return 3;
        case 4: s[0] = { 1, 80, 2.0, 0.7 }; s[1] = { 0, 400, -1.5, 1.0 }; s[2] = { 2, 10000, 3.0, 0.9 }; return 3;
        case 5: s[0] = { 1, 100, 3.0, 0.6 }; s[1] = { 2, 10000, 3.0, 0.6 }; return 2;
        case 6: s[0] = { 1, 120, 1.5, 0.6 }; s[1] = { 0, 2000, 1.0, 0.7 }; s[2] = { 2, 12000, -4.0, 0.6 }; return 3;
        case 7: s[0] = { 0, 60, 3.0, 1.0 }; s[1] = { 0, 8000, -1.0, 0.8 }; s[2] = { 2, 14000, -3.0, 0.6 }; return 3;
        default: return 0;
    }
}
inline Biquad designChar (const CharSection& c, double amount, double fs)
{
    const double g = c.g * amount;
    return c.kind == 1 ? rbjLowShelf (fs, c.f, g, c.q) : c.kind == 2 ? rbjHighShelf (fs, c.f, g, c.q) : rbjBell (fs, c.f, g, c.q);
}
inline double characterResponseDb (int style, double amount, double f, double fs)
{
    CharSection s[kMaxCharSections];
    const int n = characterSections (style, s);
    double db = 0;
    const double w = 2 * kPi * f / fs;
    for (int i = 0; i < n; ++i) db += 10.0 * std::log10 (std::max (1e-30, digitalMagSq (designChar (s[i], amount, fs), w)));
    return db;
}
inline double airResponseDb (double fs, double freq, double gain, double f)
{
    return 10.0 * std::log10 (std::max (1e-30, digitalMagSq (rbjHighShelf (fs, freq, gain, 0.5), 2 * kPi * f / fs)));
}

// ---------------------------------------------------------------- stage
class Wave2Stage
{
public:
    void prepare (double sampleRate)
    {
        fs = sampleRate;
        kfA = 1.0 - std::exp (-1.0 / (fs * 0.0005)); kfR = 1.0 - std::exp (-1.0 / (fs * 0.015));
        ksA = 1.0 - std::exp (-1.0 / (fs * 0.025)); ksR = 1.0 - std::exp (-1.0 / (fs * 0.12));
        kwR = 1.0 - std::exp (-1.0 / (fs * 0.008));
        // decimate to about 12 kHz for the pitch tracker
        dec = std::max (1, (int) std::lround (fs / 12000.0));
        fsd = fs / dec;
        ring.assign (2048, 0.f); win.assign (2048, 0.f); d.assign (512, 0.0); cm.assign (512, 0.0);
        reset();
        setParams (P);
    }
    void reset()
    {
        for (auto& c : chains) for (auto& s : c) s = Sect();
        for (int ch = 0; ch < 2; ++ch) for (auto& s : pitchSect[ch]) s = Sect();
        for (auto& s : airSect) s = Sect();
        for (auto& s : excHp) s = Sect();
        envF = envS = wSm = 0.0;
        std::fill (ring.begin(), ring.end(), 0.f);
        ringPos = 0; acc = 0.0; accN = 0; hop = 0;
        voiced = false; fTarget = fCur = 0.0; activity = 0.0; holdLeft = 0;
        pitchHz.store (0.f); pitchAct.store (0.f);
    }
    void setParams (const Wave2Params& p)
    {
        const bool styleChanged = p.chStyle != P.chStyle;
        P = p;
        if (fs <= 0) return;
        // transient / tonal branches
        for (int br = 0; br < 2; ++br)
        {
            const float* g = br == 0 ? P.tsT : P.tsN;
            Chain& c = chains[br];
            c[0].c = std::fabs (g[0]) > 0.01f ? rbjLowShelf (fs, 200.0, g[0], 0.7) : Biquad();
            c[1].c = std::fabs (g[1]) > 0.01f ? rbjBell (fs, P.tsMidF, g[1], 0.8) : Biquad();
            c[2].c = std::fabs (g[2]) > 0.01f ? rbjHighShelf (fs, 6000.0, g[2], 0.7) : Biquad();
        }
        // character
        CharSection cs[kMaxCharSections];
        charCount = P.chStyle > 0 ? characterSections (P.chStyle, cs) : 0;
        if (styleChanged) for (auto& s : charSect) s = Sect();
        for (int i = 0; i < kMaxCharSections; ++i) charSect[i].c = i < charCount ? designChar (cs[i], P.chAmount, fs) : Biquad();
        if (P.chAmount < 0.001f) charCount = 0;
        // air
        airSect[0].c = rbjHighShelf (fs, P.airFreq, P.airGain, 0.5);
        excHp[0].c = rbjHighPass (fs, P.airFreq * 0.7, 0.707);
        if (! P.ptOn) { activity = 0; voiced = false; }
    }
    void process (float* L, float* R, int n)
    {
        const bool airActive = P.airOn && (std::fabs (P.airGain) > 0.01f || P.airColour > 0.001f);
        const bool tsActive = P.tsOn && (anyGain (P.tsT) || anyGain (P.tsN));
        const bool ptActive = P.ptOn;
        const bool chActive = charCount > 0;
        if (! (airActive || tsActive || ptActive || chActive)) { pitchAct.store (0.f); return; }

        int done = 0;
        while (done < n)
        {
            const int cnt = std::min (kChunk, n - done);
            float* l = L + done; float* r = R + done;
            if (ptActive) updatePitchBands (l, r, cnt);
            const float exc = (float) P.airColour * 2.f;
            for (int i = 0; i < cnt; ++i)
            {
                double x[2] = { l[i], r[i] };
                if (tsActive) splitEq (x);
                if (ptActive && pitchGainsOn) for (int ch = 0; ch < 2; ++ch) for (int b = 0; b < kPitchBands; ++b) if (pitchOnBand[b]) x[ch] = pitchSect[ch][b].run (ch, x[ch]);
                if (chActive) for (int ch = 0; ch < 2; ++ch) for (int s = 0; s < charCount; ++s) x[ch] = charSect[s].run (ch, x[ch]);
                if (airActive)
                    for (int ch = 0; ch < 2; ++ch)
                    {
                        double y = airSect[0].run (ch, x[ch]);
                        if (exc > 0.f)
                        {
                            const double h = excHp[0].run (ch, x[ch]);
                            y += exc * (std::tanh (2.5 * h) / 2.5 - h);     // harmonics-only residue of a soft clipper on the top band
                        }
                        x[ch] = y;
                    }
                l[i] = (float) x[0]; r[i] = (float) x[1];
            }
            done += cnt;
        }
        pitchAct.store ((float) activity, std::memory_order_relaxed);
    }

    float getPitchHz() const { return pitchHz.load (std::memory_order_relaxed); }
    float getPitchActivity() const { return pitchAct.load (std::memory_order_relaxed); }

    // exposed for tests: run the YIN tracker over a mono buffer (at the stage's sample rate); returns 0 when unvoiced
    double detectPitch (const float* x, int n, double minHz, double maxHz)
    {
        reset();
        double last = 0;
        for (int i = 0; i < n; ++i)
        {
            if (pushMono (x[i], minHz, maxHz)) last = voiced ? fTarget : 0.0;
        }
        return last;
    }

private:
    static constexpr int kChunk = 32;
    struct Sect
    {
        Biquad c; double z[2][2] {};
        inline double run (int ch, double x)
        {
            const double y = c.b0 * x + z[ch][0];
            z[ch][0] = c.b1 * x - c.a1 * y + z[ch][1];
            z[ch][1] = c.b2 * x - c.a2 * y;
            return y;
        }
    };
    using Chain = Sect[3];
    static bool anyGain (const float* g) { return std::fabs (g[0]) > 0.01f || std::fabs (g[1]) > 0.01f || std::fabs (g[2]) > 0.01f; }

    // ---- split transient / tonal
    void splitEq (double* x)
    {
        const double a = std::max (std::fabs (x[0]), std::fabs (x[1]));
        envF += (a - envF) * (a > envF ? kfA : kfR);
        envS += (a - envS) * (a > envS ? ksA : ksR);
        const double ratio = (envF + 1e-5) / (envS + 1e-5);
        const double lo = std::pow (10.0, (5.0 - 4.0 * P.tsSens) / 20.0), hi = lo * 2.0;   // sensitivity 0..1 -> 5..1 dB onset threshold, 6 dB wide
        double w = std::clamp ((ratio - lo) / (hi - lo), 0.0, 1.0);
        w = w * w * (3.0 - 2.0 * w);
        wSm += (w - wSm) * (w > wSm ? 0.3 : kwR);
        for (int ch = 0; ch < 2; ++ch)
        {
            const double t = x[ch] * wSm, n = x[ch] - t;
            double yt = t, yn = n;
            for (int s = 0; s < 3; ++s) { yt = chains[0][s].run (ch, yt); yn = chains[1][s].run (ch, yn); }
            x[ch] = yt + yn;
        }
    }

    // ---- pitch tracking (YIN on a ~12 kHz mono decimation)
    bool pushMono (float v, double minHz, double maxHz)
    {
        acc += v; ++accN;
        if (accN < dec) return false;
        ring[(size_t) ringPos] = (float) (acc / dec); ringPos = (ringPos + 1) & 2047; acc = 0; accN = 0;
        if (++hop < 128) return false;
        hop = 0;
        const int W = 512;
        const int tauMax = std::min (400, (int) std::floor (fsd / std::max (30.0, minHz)) + 1);
        const int tauMin = std::max (2, (int) std::floor (fsd / std::max (100.0, maxHz)));
        const int need = W + tauMax;
        for (int i = 0; i < need; ++i) win[(size_t) i] = ring[(size_t) ((ringPos - need + i) & 2047)];
        double e = 0; for (int i = 0; i < W; ++i) e += (double) win[(size_t) i] * win[(size_t) i];
        e /= W;
        voiced = false;
        if (e > 1e-6)
        {
            d[0] = 0; double run = 0;
            for (int tau = 1; tau <= tauMax; ++tau)
            {
                double s = 0;
                for (int j = 0; j < W; ++j) { const double df = (double) win[(size_t) j] - win[(size_t) (j + tau)]; s += df * df; }
                d[(size_t) tau] = s; run += s; cm[(size_t) tau] = run > 0 ? s * tau / run : 1.0;
            }
            int tau = -1;
            for (int t = tauMin; t < tauMax; ++t)
                if (cm[(size_t) t] < 0.15) { tau = t; while (tau + 1 < tauMax && cm[(size_t) (tau + 1)] < cm[(size_t) tau]) ++tau; break; }
            if (tau > 0)
            {
                double tt = tau;
                if (tau > 1 && tau + 1 <= tauMax)
                {
                    const double s0 = cm[(size_t) (tau - 1)], s1 = cm[(size_t) tau], s2 = cm[(size_t) (tau + 1)], den = s0 - 2 * s1 + s2;
                    if (std::fabs (den) > 1e-12) tt = tau + 0.5 * (s0 - s2) / den;
                }
                const double f0 = fsd / tt;
                if (f0 >= minHz && f0 <= maxHz) { fTarget = f0; voiced = true; }
            }
        }
        return true;
    }

    void updatePitchBands (const float* l, const float* r, int cnt)
    {
        bool updated = false;
        for (int i = 0; i < cnt; ++i) if (pushMono (0.5f * (l[i] + r[i]), P.ptMin, P.ptMax)) updated = true;
        if (updated)
        {
            if (voiced) { if (activity < 0.02 || fCur <= 0) fCur = fTarget; holdLeft = (int) (fs * 0.15); }
        }
        const double hz = fCur;
        if (holdLeft > 0) holdLeft -= cnt;
        const double tgtAct = holdLeft > 0 ? 1.0 : 0.0;
        activity += (tgtAct - activity) * (1.0 - std::exp (-(double) cnt / (fs * 0.03)));
        if (voiced && fTarget > 0) fCur += (fTarget - fCur) * (1.0 - std::exp (-(double) cnt / (fs * std::max (0.002, (double) P.ptSpeed * 0.001))));
        pitchHz.store ((float) (activity > 0.05 ? fCur : 0.0), std::memory_order_relaxed);
        pitchGainsOn = false;
        for (int b = 0; b < kPitchBands; ++b)
        {
            const double f = hz * P.pb[b].mult, g = P.pb[b].gain * activity;
            pitchOnBand[b] = hz > 0 && f < 0.45 * fs && f > 20.0 && std::fabs (g) > 0.01;
            if (pitchOnBand[b]) { pitchSect[0][b].c = rbjBell (fs, f, g, P.pb[b].q); pitchSect[1][b].c = pitchSect[0][b].c; pitchGainsOn = true; }
        }
    }

    double fs = 0, fsd = 12000;
    int dec = 4;
    Wave2Params P;
    Chain chains[2];
    Sect charSect[kMaxCharSections];
    int charCount = 0;
    Sect airSect[1], excHp[1];
    Sect pitchSect[2][kPitchBands];
    bool pitchOnBand[kPitchBands] {};
    bool pitchGainsOn = false;
    double envF = 0, envS = 0, wSm = 0, kfA = 0, kfR = 0, ksA = 0, ksR = 0, kwR = 0;
    std::vector<float> ring, win;
    std::vector<double> d, cm;
    int ringPos = 0, accN = 0, hop = 0, holdLeft = 0;
    double acc = 0;
    bool voiced = false;
    double fTarget = 0, fCur = 0, activity = 0;
    std::atomic<float> pitchHz { 0.f }, pitchAct { 0.f };
};
} // namespace prism
