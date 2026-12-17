// Acoustic Body engine: DI / piezo acoustic guitar in, mic'd guitar body out.
// Pure C++17, header only, no JUCE, so Tests/engine_test.cpp can exercise it directly.
//
// Signal flow (per sample):
//   input (mono sum) -> low cut -> piezo tamer (quack peak cut + harsh-top shelf)      = "DI"
//   DI -> modal body bank (air mode A0, top mode T1, 20 upper plate modes)            |
//   DI -> wood diffusion (high-passed allpass chain: the dense high body modes)        | per virtual mic
//   mic signal = DI + weighted modes + wood, weights from the mic's spot on the body  |
//   each mic -> proximity low shelf (by pattern and distance) -> position tilt -> mic-type EQ
//            -> automatic level match -> (stereo pair only) arrival delay
//   mics -> setup (mono / blend / stereo pair) -> air shelf -> small room -> DI blend -> dry/wet mix
//
// Real-time rules (audit PR 42): prepare() allocates, process() never does; parameters are
// smoothed at sub-block rate and mode/output weights are ramped per sample; mode retuning keeps
// resonator state so body, size or position changes don't click.
#pragma once
#include "ModalBank.h"
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace acousticbody
{
constexpr double kPi = 3.14159265358979323846;
constexpr int NumBodies = 7;
constexpr int NumMicTypes = 5;
constexpr int NumSetups = 3;
constexpr int NumModes = 22;            // air + top + 20 upper plate modes
constexpr int SubBlock = 32;
static_assert (NumModes <= ab::ModalBank::kMaxModes, "mode table larger than the bank");

inline const char* const* bodyNames()
{
    static const char* const n[NumBodies] = { "Dreadnought", "Jumbo", "Orchestra (OM)", "Parlor", "Classical (nylon)", "Archtop", "Resonator" };
    return n;
}
inline const char* const* micNames()
{
    static const char* const n[NumMicTypes] = { "Small condenser", "Large condenser", "Ribbon", "Dynamic", "Omni" };
    return n;
}
inline const char* const* setupNames()
{
    static const char* const n[NumSetups] = { "Single mic", "Two-mic blend", "Stereo pair" };
    return n;
}

// Body positions along the guitar, 0..1. The editor draws the guitar with the same map.
constexpr float PosNeckJoint = 0.30f, PosSoundHole = 0.50f, PosBridge = 0.75f;

struct MicParams
{
    float pos = 0.25f;      // 0 = 12th fret, 0.5 = sound hole, 0.75 = bridge, 1 = lower bout
    float distCm = 20.f;    // 5..100 cm
    int type = 0;           // micNames()
};

struct Params
{
    int body = 0;
    float size = 0.f;       // -1..1: smaller..bigger body (mode frequencies move opposite)
    float ring = 0.f;       // -1..1: shorter..longer body resonances (Q x0.5..x2)
    float bodyAmt = 1.f;    // 0..1.5: how much body resonance is added
    float piezo = 0.5f;     // 0..1: piezo quack and harsh-top reduction
    MicParams mic[2] { { 0.25f, 20.f, 0 }, { 0.78f, 25.f, 0 } };
    int setup = 0;          // setupNames()
    float blend = 0.5f;     // two-mic blend: 0 = mic 1 only, 1 = mic 2 only
    float width = 1.f;      // stereo pair width 0..1.5
    float di = 0.f;         // 0..1: blend of the tamed DI into the output
    float room = 0.15f;     // 0..1 room send
    float roomSize = 0.4f;  // 0..1
    float lowCut = 60.f;    // Hz
    float air = 0.f;        // 0..1 -> 0..+6 dB at 10 kHz
    float mix = 1.f;        // dry/wet
};

// ---------------------------------------------------------------- filters
struct Coefs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    std::complex<double> at (double w) const
    {
        const auto z1 = std::polar (1.0, -w), z2 = z1 * z1;
        return (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
    }
};

namespace rbj
{
    inline double clampF (double f, double fs) { return std::clamp (f, 10.0, 0.45 * fs); }
    inline Coefs norm (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        Coefs c; c.b0 = b0 / a0; c.b1 = b1 / a0; c.b2 = b2 / a0; c.a1 = a1 / a0; c.a2 = a2 / a0; return c;
    }
    inline Coefs peak (double fs, double f, double q, double db)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2 * kPi * clampF (f, fs) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
        return norm (1 + al * A, -2 * cs, 1 - al * A, 1 + al / A, -2 * cs, 1 - al / A);
    }
    inline Coefs lowShelf (double fs, double f, double db, double q = 0.707)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2 * kPi * clampF (f, fs) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q), sa = 2 * std::sqrt (A) * al;
        return norm (A * ((A + 1) - (A - 1) * cs + sa), 2 * A * ((A - 1) - (A + 1) * cs), A * ((A + 1) - (A - 1) * cs - sa),
                     (A + 1) + (A - 1) * cs + sa, -2 * ((A - 1) + (A + 1) * cs), (A + 1) + (A - 1) * cs - sa);
    }
    inline Coefs highShelf (double fs, double f, double db, double q = 0.707)
    {
        const double A = std::pow (10.0, db / 40.0), w = 2 * kPi * clampF (f, fs) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q), sa = 2 * std::sqrt (A) * al;
        return norm (A * ((A + 1) + (A - 1) * cs + sa), -2 * A * ((A - 1) + (A + 1) * cs), A * ((A + 1) + (A - 1) * cs - sa),
                     (A + 1) - (A - 1) * cs + sa, 2 * ((A - 1) - (A + 1) * cs), (A + 1) - (A - 1) * cs - sa);
    }
    inline Coefs highPass (double fs, double f, double q = 0.707)
    {
        const double w = 2 * kPi * clampF (f, fs) / fs, cs = std::cos (w), al = std::sin (w) / (2 * q);
        return norm ((1 + cs) / 2, -(1 + cs), (1 + cs) / 2, 1 + al, -2 * cs, 1 - al);
    }
}

struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, s1 = 0, s2 = 0;
    void set (const Coefs& c) { b0 = (float) c.b0; b1 = (float) c.b1; b2 = (float) c.b2; a1 = (float) c.a1; a2 = (float) c.a2; }
    void reset() { s1 = s2 = 0; }
    float process (float x)
    {
        const float y = b0 * x + s1;
        s1 = b1 * x - a1 * y + s2;
        s2 = b2 * x - a2 * y;
        return y;
    }
};

// Schroeder allpass with an integer delay.
struct Allpass
{
    std::vector<float> buf; int pos = 0, len = 1; float g = 0.6f;
    void prepare (int samples) { len = std::max (1, samples); buf.assign ((size_t) len, 0.f); pos = 0; }
    void reset() { std::fill (buf.begin(), buf.end(), 0.f); pos = 0; }
    float process (float x)
    {
        const float d = buf[(size_t) pos];
        const float v = x + g * d;
        buf[(size_t) pos] = v;
        if (++pos >= len) pos = 0;
        return d - g * v;
    }
    std::complex<double> at (double w) const
    {
        const auto zd = std::polar (1.0, -w * len);
        return (-(double) g + zd) / (1.0 - (double) g * zd);
    }
};

// Fractional delay line (linear interpolation).
struct FracDelay
{
    std::vector<float> buf; int w = 0;
    void prepare (int maxSamples) { buf.assign ((size_t) std::max (4, maxSamples + 3), 0.f); w = 0; }
    void reset() { std::fill (buf.begin(), buf.end(), 0.f); w = 0; }
    void push (float x) { buf[(size_t) w] = x; if (++w >= (int) buf.size()) w = 0; }
    // delay in samples behind the most recent push (0 = that sample)
    float read (float d) const
    {
        const int n = (int) buf.size();
        d = std::clamp (d, 0.f, (float) (n - 3));
        const int di = (int) d; const float fr = d - (float) di;
        int i0 = w - 1 - di; while (i0 < 0) i0 += n;
        int i1 = i0 - 1; if (i1 < 0) i1 += n;
        return buf[(size_t) i0] + fr * (buf[(size_t) i1] - buf[(size_t) i0]);
    }
};

// ---------------------------------------------------------------- body and mic tables
struct BodyDef
{
    float a0, t1;           // air (Helmholtz) and first top-plate mode, Hz
    float airDb, t1Db;      // their peak boost with a weight of 1
    float upperDb, tiltDbOct; // upper plate modes: level at T1 and slope per octave above it
    float qScale;           // resonance sharpness
    float wood;             // dense high-mode diffusion amount
    float trimDb;           // per-body level trim on top of the automatic match
};

inline const BodyDef& bodyDef (int b)
{
    static const BodyDef defs[NumBodies] = {
        { 100.f, 195.f, 11.0f, 9.0f, 5.0f, -1.8f, 1.00f, 0.30f, 0.f },  // Dreadnought: big low end, scooped mids
        {  92.f, 180.f, 12.0f, 9.5f, 4.5f, -2.0f, 1.10f, 0.30f, 0.f },  // Jumbo: deepest air, long ring
        { 110.f, 215.f,  9.0f, 8.0f, 5.5f, -1.4f, 1.00f, 0.32f, 0.f },  // Orchestra / OM: balanced, articulate
        { 128.f, 245.f,  7.0f, 7.0f, 6.0f, -1.2f, 0.90f, 0.34f, 0.f },  // Parlor: small, mid-forward
        { 104.f, 205.f, 10.0f, 8.0f, 4.0f, -2.6f, 0.75f, 0.22f, 0.f },  // Classical: warm, soft top end
        { 118.f, 270.f,  6.0f, 8.0f, 5.5f, -1.6f, 0.80f, 0.26f, 0.f },  // Archtop: punchy mids, short decay
        { 135.f, 520.f,  4.0f, 10.f, 6.5f, -0.8f, 1.80f, 0.45f, 0.f },  // Resonator: metal cone, nasal and ringing
    };
    return defs[std::clamp (b, 0, NumBodies - 1)];
}

// Upper plate-mode ratios relative to T1 (roughly the density of a braced spruce top).
inline const float* upperRatios()
{
    static const float r[NumModes - 2] = { 1.22f, 1.48f, 1.86f, 2.2f, 2.62f, 3.05f, 3.55f, 4.1f, 4.8f, 5.55f,
                                           6.4f, 7.4f, 8.6f, 10.0f, 11.6f, 13.4f, 15.6f, 18.0f, 21.0f, 24.5f };
    return r;
}

inline float hash11 (int i) // deterministic value in [-1, 1]
{
    uint32_t x = (uint32_t) i * 747796405u + 2891336453u;
    x = ((x >> ((x >> 28u) + 4u)) ^ x) * 277803737u;
    x = (x >> 22u) ^ x;
    return (float) (x & 0xffffu) / 32767.5f - 1.f;
}

struct MicDef { float pattern; int kindA; float fA, qA, dbA; int kindB; float fB, qB, dbB; };
enum { EqNone = 0, EqPeak, EqLowShelf, EqHighShelf };
inline const MicDef& micDef (int t)
{
    static const MicDef defs[NumMicTypes] = {
        { 0.60f, EqPeak, 12000.f, 0.7f,  2.5f, EqNone,      0.f,    0.7f,  0.f }, // small condenser: flat, open top
        { 0.65f, EqPeak,  4500.f, 0.9f,  3.0f, EqLowShelf,  90.f,   0.7f,  1.5f }, // large condenser: presence, warmth
        { 1.00f, EqHighShelf, 5000.f, 0.5f, -5.f, EqPeak,   800.f,  0.7f,  1.0f }, // ribbon: dark, figure-8 proximity
        { 0.75f, EqPeak,  4200.f, 1.1f,  4.5f, EqHighShelf, 10000.f, 0.7f, -6.f }, // dynamic: mid bite, rolled top
        { 0.00f, EqPeak, 10000.f, 0.6f,  1.5f, EqNone,      0.f,    0.7f,  0.f }, // omni: no proximity effect
    };
    return defs[std::clamp (t, 0, NumMicTypes - 1)];
}

inline Coefs micEq (double fs, int kind, double f, double q, double db)
{
    switch (kind)
    {
        case EqPeak: return rbj::peak (fs, f, q, db);
        case EqLowShelf: return rbj::lowShelf (fs, f, db, q);
        case EqHighShelf: return rbj::highShelf (fs, f, db, q);
        default: return {};
    }
}

// Wood-diffusion allpass lengths (0.53, 1.17 and 1.91 ms), shared by the engine and the editor's response display.
inline int allpassSamples (int i, double fs)
{
    static const double ms[3] = { 0.53, 1.17, 1.91 };
    return std::max (1, (int) std::lround (ms[std::clamp (i, 0, 2)] * 0.001 * fs));
}

inline float smoothstep (float a, float b, float x) { const float t = std::clamp ((x - a) / (b - a), 0.f, 1.f); return t * t * (3 - 2 * t); }

// ---------------------------------------------------------------- design (pure function of parameters)
struct MicDesign
{
    float w[NumModes] {};   // output weight of each mode (includes peak boost and body amount)
    Coefs prox, tilt, typeA, typeB;
    float makeup = 1.f, wood = 0.f, far = 0.f, delaySamples = 0.f;
};

struct Design
{
    double freq[NumModes] {}, t60[NumModes] {}, rad[NumModes] {}, gain[NumModes] {}, q[NumModes] {};
    MicDesign mic[2];
    Coefs lowCut, piezoPeak, piezoShelf, woodHp, air;
};

// Spatial weight of mode m for a mic at body position x (0..1) and far factor (0 close .. 1 far).
inline float modeWeight (int m, int body, float x, float far)
{
    if (m == 0)
    {   // air mode radiates from the sound hole: huge right at it, modest elsewhere
        const float g = (x - PosSoundHole) / 0.13f;
        const float nearShape = 0.4f + 1.2f * std::exp (-g * g);
        return nearShape + (0.75f - nearShape) * far;
    }
    const float k = 0.9f + 0.42f * (float) m;
    const float c = std::fmod (0.618034f * (float) m + 0.17f * (float) body, 1.f);
    const float s = std::cos ((float) kPi * k * (x - c));
    const float sEff = s + (0.35f - s) * far;
    const float plate = 0.55f + 0.45f * smoothstep (0.2f, 0.45f, x);   // over the fingerboard the top is further away
    const float plateEff = plate + (1.f - plate) * far;
    return plateEff * (0.4f + 0.6f * sEff);
}

inline float farFactor (float distCm) { return std::pow (std::clamp ((distCm - 5.f) / 95.f, 0.f, 1.f), 0.7f); }

inline void makeDesign (const Params& p, double fs, Design& d)
{
    const auto& b = bodyDef (p.body);
    const double fScale = std::pow (2.0, -0.35 * std::clamp (p.size, -1.f, 1.f));
    const double qMul = std::pow (2.0, std::clamp (p.ring, -1.f, 1.f));
    const float* ratios = upperRatios();

    float peakA[NumModes];
    for (int m = 0; m < NumModes; ++m)
    {
        double f, q, db;
        if (m == 0) { f = b.a0; q = 20.0 * b.qScale; db = b.airDb; }
        else if (m == 1) { f = b.t1; q = 28.0 * b.qScale; db = b.t1Db; }
        else
        {
            const int j = m - 2;
            f = b.t1 * ratios[j] * (1.0 + 0.05 * hash11 (p.body * 31 + j));
            q = (30.0 + 3.0 * j) * b.qScale;
            db = b.upperDb + b.tiltDbOct * std::log2 (f / b.t1) + 1.5 * hash11 (p.body * 57 + j + 7);
        }
        f *= fScale; q *= qMul;
        d.freq[m] = f; d.q[m] = q;
        d.t60[m] = 2.2 * q / f;
        const double r = std::exp (-6.907755 / (d.t60[m] * fs));
        d.rad[m] = r;
        d.gain[m] = 2.0 * (1.0 - r);   // Re(z) then peaks at 1 with a sine at f
        peakA[m] = f < 0.47 * fs ? (float) (std::pow (10.0, db / 20.0) - 1.0) : 0.f;
    }

    d.lowCut = rbj::highPass (fs, p.lowCut, 0.707);
    d.piezoPeak = rbj::peak (fs, 1600.0, 1.1, -10.0 * p.piezo);
    d.piezoShelf = rbj::highShelf (fs, 7000.0, -6.0 * p.piezo);
    d.woodHp = rbj::highPass (fs, 1200.0, 0.707);
    d.air = rbj::highShelf (fs, 10000.0, 6.0 * p.air);

    const float bodyAmt = std::clamp (p.bodyAmt, 0.f, 1.5f);
    // Level matching assumes a pink-ish source: equal power per octave between the low cut and 20 kHz.
    const double lc = std::clamp ((double) p.lowCut, 20.0, 2000.0), span = std::log (20000.0 / lc);
    auto bandFrac = [&] (double lo, double hi) { lo = std::max (lo, lc); hi = std::min (hi, 20000.0); return hi > lo ? std::log (hi / lo) / span : 0.0; };
    auto eqPower = [&] (int kind, double f, double q, double db)
    {
        const double G2 = std::pow (10.0, db / 10.0);
        switch (kind)
        {
            case EqPeak: return 1.0 + (G2 - 1.0) * (f > lc ? 1.0 : 0.2) * 1.5708 / (q * span * 1.4);
            case EqLowShelf: return 1.0 + (G2 - 1.0) * bandFrac (lc, f);
            case EqHighShelf: return 1.0 + (G2 - 1.0) * bandFrac (f, 20000.0);
            default: return 1.0;
        }
    };
    const float dmin = std::min (p.mic[0].distCm, p.mic[1].distCm);
    for (int k = 0; k < 2; ++k)
    {
        auto& md = d.mic[k];
        const auto& mp = p.mic[k];
        const float x = std::clamp (mp.pos, 0.f, 1.f), dist = std::clamp (mp.distCm, 5.f, 100.f);
        const float far = farFactor (dist);
        md.far = far;
        double power = 1.0;
        for (int m = 0; m < NumModes; ++m)
        {
            const float a = peakA[m] * modeWeight (m, p.body, x, far) * bodyAmt;
            md.w[m] = a;
            if (d.freq[m] > 0.7 * lc)   // pink-noise power added by a Lorentzian peak (area pi/2Q in log frequency)
                power += ((1.0 + a) * (1.0 + a) - 1.0) * 1.5708 / (d.q[m] * span);
        }
        const auto& mt = micDef (mp.type);
        const double proxDb = mt.pattern * 4.5 * std::max (0.0, std::log2 (60.0 / dist));
        const double tiltDb = (2.5 - 7.0 * x) * (1.0 - 0.6 * far) - 1.5 * far;
        md.prox = rbj::lowShelf (fs, 150.0, proxDb);
        md.tilt = rbj::highShelf (fs, 3500.0, tiltDb, 0.6);
        md.typeA = micEq (fs, mt.kindA, mt.fA, mt.qA, mt.dbA);
        md.typeB = micEq (fs, mt.kindB, mt.fB, mt.qB, mt.dbB);
        md.wood = b.wood * std::min (bodyAmt, 1.f) * (0.55f + 0.45f * smoothstep (0.2f, 0.45f, x));
        const double P = std::pow (10.0, proxDb / 20.0), T = std::pow (10.0, tiltDb / 20.0);
        power *= (1.0 + (P * P - 1.0) * bandFrac (lc, 190.0)) * (1.0 + (T * T - 1.0) * bandFrac (3000.0, 20000.0));
        power *= eqPower (mt.kindA, mt.fA, mt.qA, mt.dbA) * eqPower (mt.kindB, mt.fB, mt.qB, mt.dbB);
        power += md.wood * md.wood * bandFrac (1200.0, 20000.0);
        md.makeup = (float) (std::pow (10.0, b.trimDb / 20.0) / std::sqrt (std::max (0.1, power)));
        md.delaySamples = p.setup == 2 ? (float) ((dist - dmin) * 0.01 / 343.0 * fs) : 0.f;
    }
}

// Magnitude (dB) of one mic's path at frequency f, from the DI input to the mic output
// before setup, room, DI blend and mix. Used by the editor's response display.
inline double responseDb (const Design& d, double fs, int mic, double f, const Allpass* ap = nullptr)
{
    const double w = 2 * kPi * f / fs;
    const auto e = std::polar (1.0, -w);
    std::complex<double> modal (1.0, 0.0);
    const auto& md = d.mic[std::clamp (mic, 0, 1)];
    for (int m = 0; m < NumModes; ++m)
    {
        if (std::abs (md.w[m]) < 1e-12f) continue;
        const auto p = std::polar (d.rad[m], 2 * kPi * d.freq[m] / fs);
        modal += (double) md.w[m] * d.gain[m] * 0.5 * (1.0 / (1.0 - p * e) + 1.0 / (1.0 - std::conj (p) * e));
    }
    std::complex<double> wood = (double) md.wood * d.woodHp.at (w);
    if (ap != nullptr)
    {
        wood *= ap[0].at (w) * ap[1].at (w);
        if (mic == 0) wood *= ap[2].at (w);
    }
    const auto h = d.lowCut.at (w) * d.piezoPeak.at (w) * d.piezoShelf.at (w) * (modal + wood)
                 * md.prox.at (w) * md.tilt.at (w) * md.typeA.at (w) * md.typeB.at (w) * (double) md.makeup * d.air.at (w);
    return 20.0 * std::log10 (std::max (1e-9, std::abs (h)));
}

// ---------------------------------------------------------------- small room
class Room
{
public:
    void prepare (double rate)
    {
        fs = rate;
        er.prepare ((int) (fs * 0.12));
        for (auto& l : lines) l.prepare ((int) (fs * 0.11));
        damp = 1.f - (float) std::exp (-2 * kPi * 6000.0 / fs);
        clear();
        setSize (0.4f);
    }
    void clear() { er.reset(); for (auto& l : lines) l.reset(); for (auto& s : lp) s = 0; }

    void setSize (float size)
    {
        const float sc = 0.6f + 1.0f * std::clamp (size, 0.f, 1.f);
        static const float tl[6] = { 7.1f, 11.3f, 17.9f, 23.4f, 31.7f, 41.2f }, tr[6] = { 8.3f, 13.1f, 19.6f, 26.0f, 34.4f, 44.9f };
        static const float base[4] = { 29.7f, 37.1f, 41.3f, 53.9f };
        for (int i = 0; i < 6; ++i) { tapL[i] = tl[i] * sc * 0.001f * (float) fs; tapR[i] = tr[i] * sc * 0.001f * (float) fs; }
        const float t60 = 0.2f + 1.0f * std::clamp (size, 0.f, 1.f);
        for (int i = 0; i < 4; ++i)
        {
            len[i] = base[i] * sc * 0.001f * (float) fs;
            fb[i] = std::pow (10.f, -3.f * (len[i] / (float) fs) / t60);
        }
    }

    void process (float inL, float inR, float& outL, float& outR)
    {
        static const float gains[6] = { 0.5f, 0.42f, 0.35f, 0.3f, 0.24f, 0.18f };
        const float x = 0.5f * (inL + inR);
        er.push (x);
        float eL = 0, eR = 0;
        for (int i = 0; i < 6; ++i) { eL += gains[i] * er.read (tapL[i]); eR += gains[i] * er.read (tapR[i]); }
        const float feed = 0.5f * x + 0.25f * (eL + eR);
        float y[4];
        for (int i = 0; i < 4; ++i)
        {
            lp[i] += (lines[i].read (len[i]) - lp[i]) * damp;
            y[i] = lp[i];
        }
        const float h = 0.5f * (y[0] + y[1] + y[2] + y[3]);
        static const float sg[4] = { 1.f, -1.f, 1.f, -1.f };
        for (int i = 0; i < 4; ++i) lines[i].push ((y[i] - h) * fb[i] + feed * sg[i]);
        outL = eL + 0.5f * (y[0] + y[2]);
        outR = eR + 0.5f * (y[1] + y[3]);
    }

private:
    double fs = 44100;
    FracDelay er, lines[4];
    float tapL[6] {}, tapR[6] {}, len[4] {}, fb[4] {}, lp[4] {}, damp = 0.5f;
};

// ---------------------------------------------------------------- engine
class Engine
{
public:
    void prepare (double rate)
    {
        fs = rate;
        bank.silence();
        bank.setSize (NumModes);
        for (int i = 0; i < 3; ++i) ap[i].prepare (allpassSamples (i, fs));
        for (auto& dl : micDelay) dl.prepare ((int) (fs * 0.0035) + 2);
        room.prepare (fs);
        first = true;
        reset();
    }

    void reset()
    {
        bank.silence();
        for (auto& a : ap) a.reset();
        for (auto& dl : micDelay) dl.reset();
        room.clear();
        for (auto* f : { &lowCut, &piezoPeak, &piezoShelf, &woodHp, &airL, &airR }) f->reset();
        for (auto& m : micF) for (auto& f : m) f.reset();
    }

    const Allpass* allpasses() const { return ap; }

    // In-place safe: each sample's input is read before its output is written.
    void process (const float* inL, const float* inR, float* outL, float* outR, int n, bool stereo, const Params& target)
    {
        for (int start = 0; start < n; start += SubBlock)
        {
            const int len = std::min (SubBlock, n - start);
            updateParams (target, len);
            runBlock (inL + start, inR + start, outL + start, outR + start, len, stereo);
        }
    }

    float getMicLevel (int k) const { return micLevel[std::clamp (k, 0, 1)]; }

private:
    struct Ramp
    {
        float cur = 0, step = 0;
        void to (float t, int len) { step = (t - cur) / (float) len; }
        void snap (float t) { cur = t; step = 0; }
        float next() { cur += step; return cur; }
    };

    void updateParams (const Params& t, int len)
    {
        const float a = first ? 1.f : 1.f - std::exp (-(float) len / (0.03f * (float) fs));
        auto sm = [a] (float& c, float v) { c += (v - c) * a; };
        Params& s = smooth;
        s.body = t.body; s.setup = t.setup;
        sm (s.size, t.size); sm (s.ring, t.ring); sm (s.bodyAmt, t.bodyAmt); sm (s.piezo, t.piezo);
        for (int k = 0; k < 2; ++k) { sm (s.mic[k].pos, t.mic[k].pos); sm (s.mic[k].distCm, t.mic[k].distCm); s.mic[k].type = t.mic[k].type; }
        sm (s.blend, t.blend); sm (s.width, t.width); sm (s.di, t.di); sm (s.room, t.room); sm (s.roomSize, t.roomSize);
        // low cut glides in log frequency so sweeps sound even
        s.lowCut = std::exp (std::log (std::max (1.f, s.lowCut)) + (std::log (std::max (1.f, t.lowCut)) - std::log (std::max (1.f, s.lowCut))) * a);
        sm (s.air, t.air); sm (s.mix, t.mix);

        if (first || changed (s, designed))
        {
            makeDesign (s, fs, design);
            designed = s;
            for (int m = 0; m < NumModes; ++m) bank.setMode (m, design.freq[m], design.t60[m], design.gain[m], fs);
            lowCut.set (design.lowCut); piezoPeak.set (design.piezoPeak); piezoShelf.set (design.piezoShelf);
            woodHp.set (design.woodHp); airL.set (design.air); airR.set (design.air);
            for (int k = 0; k < 2; ++k)
            {
                micF[k][0].set (design.mic[k].prox); micF[k][1].set (design.mic[k].tilt);
                micF[k][2].set (design.mic[k].typeA); micF[k][3].set (design.mic[k].typeB);
            }
            room.setSize (s.roomSize);
        }

        const float farAvg = s.setup == 0 ? design.mic[0].far : 0.5f * (design.mic[0].far + design.mic[1].far);
        const float tgt[NumRamps] = {
            design.mic[0].makeup, design.mic[1].makeup, design.mic[0].wood, design.mic[1].wood,
            design.mic[0].delaySamples, design.mic[1].delaySamples,
            s.blend, s.width, s.di, s.room * (0.4f + 0.6f * farAvg), 1.f - 0.35f * s.room * farAvg, s.mix,
            s.setup == 0 ? 1.f : 0.f, s.setup == 1 ? 1.f : 0.f, s.setup == 2 ? 1.f : 0.f };
        for (int i = 0; i < NumRamps; ++i) { if (first) ramps[i].snap (tgt[i]); else ramps[i].to (tgt[i], len); }
        for (int k = 0; k < 2; ++k)
            for (int m = 0; m < NumModes; ++m)
            {
                if (first) w[k][m] = design.mic[k].w[m], dw[k][m] = 0;
                else dw[k][m] = (design.mic[k].w[m] - w[k][m]) / (float) len;
            }
        first = false;
    }

    static bool changed (const Params& a, const Params& b)
    {
        auto ne = [] (float x, float y) { return std::abs (x - y) > 1e-5f * (1.f + std::abs (y)); };
        if (a.body != b.body || a.setup != b.setup || a.mic[0].type != b.mic[0].type || a.mic[1].type != b.mic[1].type) return true;
        return ne (a.size, b.size) || ne (a.ring, b.ring) || ne (a.bodyAmt, b.bodyAmt) || ne (a.piezo, b.piezo)
            || ne (a.mic[0].pos, b.mic[0].pos) || ne (a.mic[0].distCm, b.mic[0].distCm)
            || ne (a.mic[1].pos, b.mic[1].pos) || ne (a.mic[1].distCm, b.mic[1].distCm)
            || ne (a.roomSize, b.roomSize) || ne (a.lowCut, b.lowCut) || ne (a.air, b.air);
    }

    void runBlock (const float* inL, const float* inR, float* outL, float* outR, int n, bool stereo)
    {
        float pk[2] = { micLevel[0] * 0.95f, micLevel[1] * 0.95f };
        for (int i = 0; i < n; ++i)
        {
            const float dryL = inL[i], dryR = stereo ? inR[i] : dryL;
            float x = stereo ? 0.5f * (dryL + dryR) : dryL;
            x = piezoShelf.process (piezoPeak.process (lowCut.process (x)));

            for (int m = 0; m < NumModes; ++m) { w[0][m] += dw[0][m]; w[1][m] += dw[1][m]; }
            float yA, yB;
            bank.processWeighted (x, w[0], w[1], yA, yB);

            const float a1 = ap[0].process (woodHp.process (x));
            const float a2 = ap[1].process (a1);
            const float a3 = ap[2].process (a2);

            const float mk0 = ramps[0].next(), mk1 = ramps[1].next(), wd0 = ramps[2].next(), wd1 = ramps[3].next();
            const float dl0 = ramps[4].next(), dl1 = ramps[5].next();
            const float blend = ramps[6].next(), width = ramps[7].next(), di = ramps[8].next();
            const float send = ramps[9].next(), direct = ramps[10].next(), mix = ramps[11].next();
            const float gMono = ramps[12].next(), gBlend = ramps[13].next(), gPair = ramps[14].next();

            float m1 = x + yA + wd0 * a3, m2 = x + yB + wd1 * a2;
            for (auto& f : micF[0]) m1 = f.process (m1);
            for (auto& f : micF[1]) m2 = f.process (m2);
            m1 *= mk0; m2 *= mk1;
            pk[0] = std::max (pk[0], std::abs (m1)); pk[1] = std::max (pk[1], std::abs (m2));

            micDelay[0].push (m1); micDelay[1].push (m2);
            const float d1 = micDelay[0].read (dl0), d2 = micDelay[1].read (dl1);

            // routing: crossfaded so a setup change never clicks
            const float bl = (1.f - blend) * m1 + blend * m2;
            const float mid = 0.5f * (d1 + d2), side = 0.5f * (d1 - d2) * width;
            float wl = gMono * m1 + gBlend * bl + gPair * (mid + side);
            float wr = gMono * m1 + gBlend * bl + gPair * (mid - side);
            wl = airL.process (wl); wr = airR.process (wr);

            float rl, rr;
            room.process (wl * send, wr * send, rl, rr);
            wl = wl * direct + 0.7f * rl;
            wr = wr * direct + 0.7f * rr;

            wl += di * (x - wl); wr += di * (x - wr);
            float oL = dryL + mix * (wl - dryL), oR = dryR + mix * (wr - dryR);
            if (! stereo) oL = oR = 0.5f * (oL + oR);
            outL[i] = oL;
            if (stereo) outR[i] = oR;
        }
        bank.flushTiny();
        micLevel[0] = pk[0]; micLevel[1] = pk[1];
    }

    static constexpr int NumRamps = 15;
    double fs = 44100;
    bool first = true;
    ab::ModalBank bank;
    Allpass ap[3];
    FracDelay micDelay[2];
    Room room;
    Biquad lowCut, piezoPeak, piezoShelf, woodHp, airL, airR;
    Biquad micF[2][4];
    Design design;
    Params smooth, designed;
    Ramp ramps[NumRamps];
    float w[2][NumModes] {}, dw[2][NumModes] {};
    float micLevel[2] {};
};
} // namespace acousticbody
