// Headphone Room DSP engine: headphone correction EQ, Bauer-style crossfeed and a virtual
// speaker room (two speakers in a shoebox room, heard through a simple spherical-head model).
// JUCE-free so it can be unit tested on its own (Tests/engine_test.cpp).
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <complex>
#include <vector>

namespace hr
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kSpeedOfSound = 343.0;  // m/s
constexpr double kHeadRadius = 0.0875;   // m, average adult head

// Exact float comparison without -Wfloat-equal noise (used to detect parameter changes).
inline bool same (float a, float b) { return ! (a < b) && ! (b < a); }

//==============================================================================
// Biquads (RBJ cookbook)
enum class BandType { Peak, LowShelf, HighShelf };
struct Band { BandType type; float freq, q, db; };

struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;
    inline float process (float x)
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
    void reset() { z1 = z2 = 0; }
    void copyCoefs (const Biquad& o) { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }
    double magnitudeDb (double f, double sr) const
    {
        const std::complex<double> z = std::polar (1.0, -2.0 * kPi * f / sr);
        const auto num = b0 + b1 * z + b2 * z * z, den = 1.0 + a1 * z + a2 * z * z;
        return 20.0 * std::log10 (std::max (1e-12, std::abs (num) / std::abs (den)));
    }
};

inline Biquad design (const Band& b, double sr)
{
    Biquad q;
    const double f = std::clamp ((double) b.freq, 10.0, 0.45 * sr);
    const double A = std::pow (10.0, b.db / 40.0), w0 = 2.0 * kPi * f / sr;
    const double c = std::cos (w0), s = std::sin (w0), alpha = s / (2.0 * std::max (0.05f, b.q)), sq = 2.0 * std::sqrt (A) * alpha;
    double b0, b1, b2, a0, a1, a2;
    switch (b.type)
    {
        case BandType::Peak:
            b0 = 1 + alpha * A; b1 = -2 * c; b2 = 1 - alpha * A; a0 = 1 + alpha / A; a1 = -2 * c; a2 = 1 - alpha / A; break;
        case BandType::LowShelf:
            b0 = A * ((A + 1) - (A - 1) * c + sq); b1 = 2 * A * ((A - 1) - (A + 1) * c); b2 = A * ((A + 1) - (A - 1) * c - sq);
            a0 = (A + 1) + (A - 1) * c + sq;       a1 = -2 * ((A - 1) + (A + 1) * c);    a2 = (A + 1) + (A - 1) * c - sq; break;
        case BandType::HighShelf:
        default:
            b0 = A * ((A + 1) + (A - 1) * c + sq); b1 = -2 * A * ((A - 1) + (A + 1) * c); b2 = A * ((A + 1) + (A - 1) * c - sq);
            a0 = (A + 1) - (A - 1) * c + sq;       a1 = 2 * ((A - 1) - (A + 1) * c);      a2 = (A + 1) - (A - 1) * c - sq; break;
    }
    q.b0 = b0 / a0; q.b1 = b1 / a0; q.b2 = b2 / a0; q.a1 = a1 / a0; q.a2 = a2 / a0;
    return q;
}

//==============================================================================
// Headphone profiles. Each one describes how a *type* of headphone typically deviates from a
// neutral (diffuse-field-like) target. These are generic category curves, not measurements of a
// particular model; the correction applies the inverse, scaled by Amount.
struct Profile
{
    const char* name;
    const char* blurb;
    int numBands;
    Band bands[6];
};

inline const std::array<Profile, 8>& profiles()
{
    static const std::array<Profile, 8> p {{
        { "None (flat)", "No correction: only the target and tone controls apply.", 0, {} },
        { "Closed-back studio", "Typical closed monitor: lean sub-bass, a 3 kHz bump and a sharp 8-9 kHz peak.", 4,
          { { BandType::LowShelf, 90.f, 0.7f, -3.5f }, { BandType::Peak, 3000.f, 1.4f, 3.f }, { BandType::Peak, 8500.f, 3.f, 5.f }, { BandType::HighShelf, 14000.f, 0.7f, -3.f } } },
        { "Open-back reference", "Open dynamic or planar: sub-bass roll-off, a slight upper-mid dip and a 10 kHz lift.", 4,
          { { BandType::LowShelf, 45.f, 0.6f, -5.f }, { BandType::Peak, 4500.f, 1.2f, -2.f }, { BandType::Peak, 10000.f, 2.5f, 3.5f }, { BandType::Peak, 250.f, 1.f, 0.8f } } },
        { "Bass-heavy consumer", "Fashion or wireless closed-back: big bass shelf, recessed presence, soft top end.", 4,
          { { BandType::LowShelf, 130.f, 0.7f, 7.f }, { BandType::Peak, 400.f, 1.f, 1.5f }, { BandType::Peak, 2800.f, 1.f, -3.5f }, { BandType::HighShelf, 9000.f, 0.7f, -2.5f } } },
        { "Bright analytic", "Detail-forward headphone: thin low end and an elevated 5-12 kHz region.", 3,
          { { BandType::LowShelf, 110.f, 0.7f, -2.5f }, { BandType::Peak, 6000.f, 1.5f, 4.f }, { BandType::HighShelf, 10000.f, 0.7f, 3.f } } },
        { "In-ear monitors", "Typical IEM: warm bass shelf, strong ear-gain peak near 3 kHz and an 8 kHz resonance.", 4,
          { { BandType::LowShelf, 120.f, 0.7f, 4.f }, { BandType::Peak, 3200.f, 1.3f, 4.f }, { BandType::Peak, 8000.f, 3.5f, 4.5f }, { BandType::HighShelf, 13000.f, 0.7f, -4.f } } },
        { "Earbuds", "Unsealed earbuds: little real bass, a forward midrange and a rolled-off top.", 4,
          { { BandType::LowShelf, 150.f, 0.6f, -6.f }, { BandType::Peak, 1500.f, 1.f, 2.5f }, { BandType::Peak, 4000.f, 2.f, 2.f }, { BandType::HighShelf, 9000.f, 0.7f, -4.f } } },
        { "Gaming headset", "V-shaped headset: boosted bass, scooped mids, hyped 6-8 kHz.", 4,
          { { BandType::LowShelf, 110.f, 0.7f, 5.f }, { BandType::Peak, 1000.f, 0.9f, -3.f }, { BandType::Peak, 7000.f, 2.f, 4.5f }, { BandType::Peak, 3000.f, 2.f, -1.5f } } },
    }};
    return p;
}

// Targets: what "correct" should sound like after the inverse profile.
inline const char* targetName (int i) { static const char* n[] = { "Flat", "Warm", "Bright", "Speaker-like" }; return n[std::clamp (i, 0, 3)]; }
constexpr int kNumTargets = 4;
inline int targetBands (int t, Band* out)
{
    switch (t)
    {
        case 1: out[0] = { BandType::LowShelf, 110.f, 0.7f, 3.f };   out[1] = { BandType::HighShelf, 7000.f, 0.6f, -2.f }; return 2;
        case 2: out[0] = { BandType::LowShelf, 90.f, 0.7f, -1.f };   out[1] = { BandType::HighShelf, 6000.f, 0.6f, 2.f };  return 2;
        case 3: out[0] = { BandType::LowShelf, 105.f, 0.7f, 4.f };   out[1] = { BandType::HighShelf, 3000.f, 0.5f, -3.f }; return 2;  // in-room speaker tilt
        default: return 0;
    }
}

struct CorrectionSettings
{
    int profile = 0, target = 0;
    float amount = 1.f;                         // 0..1, how much of the inverse profile is applied
    float bassDb = 0, presenceDb = 0, airDb = 0;
    bool operator== (const CorrectionSettings& o) const
    {
        return profile == o.profile && target == o.target && same (amount, o.amount) && same (bassDb, o.bassDb) && same (presenceDb, o.presenceDb) && same (airDb, o.airDb);
    }
    bool operator!= (const CorrectionSettings& o) const { return ! (*this == o); }
};

constexpr int kMaxCorrBands = 12;
inline int correctionBands (const CorrectionSettings& s, Band* out)
{
    int n = 0;
    const auto& p = profiles()[(size_t) std::clamp (s.profile, 0, (int) profiles().size() - 1)];
    for (int i = 0; i < p.numBands; ++i) { Band b = p.bands[i]; b.db = -b.db * std::clamp (s.amount, 0.f, 1.f); out[n++] = b; }
    n += targetBands (s.target, out + n);
    out[n++] = { BandType::LowShelf, 100.f, 0.7f, s.bassDb };
    out[n++] = { BandType::Peak, 3000.f, 0.9f, s.presenceDb };
    out[n++] = { BandType::HighShelf, 10000.f, 0.7f, s.airDb };
    return n;
}

// The assumed headphone response (what the profile says the headphone adds), in dB.
inline double profileDb (int profile, double f, double sr)
{
    const auto& p = profiles()[(size_t) std::clamp (profile, 0, (int) profiles().size() - 1)];
    double db = 0;
    for (int i = 0; i < p.numBands; ++i) db += design (p.bands[i], sr).magnitudeDb (f, sr);
    return db;
}

inline double correctionDb (const CorrectionSettings& s, double f, double sr)
{
    Band b[kMaxCorrBands];
    const int n = correctionBands (s, b);
    double db = 0;
    for (int i = 0; i < n; ++i) if (std::fabs (b[i].db) > 0.01f) db += design (b[i], sr).magnitudeDb (f, sr);
    return db;
}

// Highest boost of the correction curve between 20 Hz and 20 kHz (used for automatic headroom).
inline double maxBoostDb (const CorrectionSettings& s, double sr)
{
    double m = 0;
    for (int i = 0; i <= 120; ++i)
    {
        const double f = 20.0 * std::pow (1000.0, i / 120.0);
        if (f < 0.45 * sr) m = std::max (m, correctionDb (s, f, sr));
    }
    return m;
}

class Correction
{
public:
    void prepare (double rate) { sr = rate; valid = false; for (auto& c : ch) for (auto& b : c) b.reset(); }
    void set (const CorrectionSettings& s)
    {
        if (valid && s == cur) return;
        cur = s; valid = true;
        Band b[kMaxCorrBands];
        const int total = correctionBands (s, b);
        n = 0;
        for (int i = 0; i < total; ++i)
        {
            if (std::fabs (b[i].db) < 0.01f) continue;
            const Biquad d = design (b[i], sr);
            for (auto& c : ch) c[(size_t) n].copyCoefs (d);   // keep filter state: no click on changes
            ++n;
        }
        for (int i = n; i < kMaxCorrBands; ++i) for (auto& c : ch) c[(size_t) i].reset();
        boostDb = maxBoostDb (s, sr);
    }
    void process (float* L, float* R, int num)
    {
        for (int k = 0; k < n; ++k)
        {
            auto& bl = ch[0][(size_t) k]; auto& br = ch[1][(size_t) k];
            for (int i = 0; i < num; ++i) { L[i] = bl.process (L[i]); R[i] = br.process (R[i]); }
        }
    }
    int activeBands() const { return n; }
    double maxBoost() const { return boostDb; }

private:
    double sr = 48000.0, boostDb = 0;
    CorrectionSettings cur;
    bool valid = false;
    int n = 0;
    std::array<std::array<Biquad, kMaxCorrBands>, 2> ch;
};

//==============================================================================
// Simple fractional delay line (linear interpolation), power-of-two ring buffer.
class DelayLine
{
public:
    void prepare (int maxSamples)
    {
        int sz = 1; while (sz < maxSamples + 4) sz <<= 1;
        buf.assign ((size_t) sz, 0.f); mask = sz - 1; w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.f); }
    inline void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // d = 0 returns the sample just pushed
    inline float read (float d) const
    {
        const int di = (int) d; const float fr = d - (float) di;
        const float a = buf[(size_t) ((w - 1 - di) & mask)], b = buf[(size_t) ((w - 2 - di) & mask)];
        return a + (b - a) * fr;
    }
    int capacity() const { return mask - 2; }

private:
    std::vector<float> buf { 0.f, 0.f, 0.f, 0.f };
    int mask = 3, w = 0;
};

struct OnePole
{
    float a = 0, z = 0;
    void setCutoff (double f, double sr) { a = (float) std::exp (-2.0 * kPi * std::min (f, 0.49 * sr) / sr); }
    inline float lp (float x) { z = x + a * (z - x); return z; }
    void reset() { z = 0; }
};

//==============================================================================
// Crossfeed (Bauer stereophonic-to-binaural style). Each ear also hears the opposite channel,
// low-passed and delayed by an interaural time difference; the direct path gets a matching low
// shelf so a centred (mono) signal keeps a flat level. Amount 0..1 maps to a cross-feed gain of
// 0..0.5 (off..-6 dB) at low frequencies.
class Crossfeed
{
public:
    static constexpr double kItdSeconds = 0.0003;
    static float feedGain (float amount) { return 0.5f * std::clamp (amount, 0.f, 1.f); }

    void prepare (double rate)
    {
        sr = rate;
        for (auto& d : dl) { d.prepare ((int) (sr * 0.002) + 4); d.clear(); }
        for (auto& f : lp) f.reset();
        for (auto& s : shelf) s.reset();
        valid = false;
    }
    void set (float amount, float cutoffHz)
    {
        if (valid && same (amount, curAmt) && same (cutoffHz, curCut)) return;
        curAmt = amount; curCut = cutoffHz; valid = true;
        g = feedGain (amount);
        const float shelfDb = 20.f * std::log10 (std::max (1e-3f, 1.f - g));
        const Biquad s = design ({ BandType::LowShelf, cutoffHz * 1.25f, 0.6f, shelfDb }, sr);
        for (auto& sh : shelf) sh.copyCoefs (s);
        for (auto& f : lp) f.setCutoff (cutoffHz, sr);
    }
    void process (float* L, float* R, int n)
    {
        const float d = (float) (kItdSeconds * sr);
        for (int i = 0; i < n; ++i)
        {
            const float l = L[i], r = R[i];
            // two cascaded one-poles: 12 dB/oct cross path
            const float cl = lp[1].lp (lp[0].lp (l)), cr = lp[3].lp (lp[2].lp (r));
            dl[0].push (cl); dl[1].push (cr);
            L[i] = shelf[0].process (l) + g * dl[1].read (d);
            R[i] = shelf[1].process (r) + g * dl[0].read (d);
        }
    }

private:
    double sr = 48000.0;
    float g = 0, curAmt = -1, curCut = -1;
    bool valid = false;
    DelayLine dl[2];
    OnePole lp[4];
    Biquad shelf[2];
};

//==============================================================================
// Virtual speaker room.
struct RoomPreset
{
    const char* name;
    float width, depth, height;   // metres
    float reflect;                // wall reflection coefficient (pressure)
    float dampHz;                 // reflections are low-passed here (absorptive surfaces)
    float rt60;                   // seconds, late tail
    float tailLevel;              // late tail level relative to the direct sound
};

inline const std::array<RoomPreset, 6>& rooms()
{
    static const std::array<RoomPreset, 6> r {{
        { "Treated studio", 4.2f, 5.5f, 2.8f, 0.42f, 6000.f, 0.22f, 0.10f },
        { "Control room",   5.5f, 7.0f, 3.2f, 0.58f, 8000.f, 0.35f, 0.16f },
        { "Living room",    4.5f, 5.2f, 2.6f, 0.70f, 4500.f, 0.55f, 0.24f },
        { "Large studio",   9.0f, 12.f, 4.5f, 0.68f, 6500.f, 0.85f, 0.26f },
        { "Club",           14.f, 18.f, 6.0f, 0.75f, 3500.f, 1.40f, 0.34f },
        { "Anechoic",       6.0f, 6.0f, 3.0f, 0.00f, 8000.f, 0.05f, 0.00f },
    }};
    return r;
}

struct Vec3 { double x, y, z; };

// Geometry of the virtual setup. Listener faces +y; speakers sit symmetrically at +/- angle.
struct Geometry
{
    RoomPreset room;
    Vec3 listener;
    Vec3 speaker[2];          // 0 = left, 1 = right
    Vec3 image[2][6];         // first-order image sources per speaker (walls: -x, +x, -y, +y, floor, ceiling)
    float distance;           // actual distance after clamping to the room
};

inline Geometry makeGeometry (int roomIndex, float angleDeg, float distance)
{
    Geometry g;
    g.room = rooms()[(size_t) std::clamp (roomIndex, 0, (int) rooms().size() - 1)];
    const double W = g.room.width, D = g.room.depth, H = g.room.height, ear = 1.2;
    g.listener = { W * 0.5, D * 0.38, ear };
    const double a = std::clamp ((double) angleDeg, 5.0, 80.0) * kPi / 180.0;
    double d = std::max (0.3, (double) distance);
    // keep speakers at least 0.3 m from the walls
    d = std::min (d, (D - 0.3 - g.listener.y) / std::cos (a));
    d = std::min (d, (W * 0.5 - 0.3) / std::sin (a));
    g.distance = (float) d;
    for (int s = 0; s < 2; ++s)
    {
        const double side = s == 0 ? -1.0 : 1.0;
        const Vec3 p { g.listener.x + side * d * std::sin (a), g.listener.y + d * std::cos (a), ear };
        g.speaker[s] = p;
        g.image[s][0] = { -p.x, p.y, p.z };
        g.image[s][1] = { 2 * W - p.x, p.y, p.z };
        g.image[s][2] = { p.x, -p.y, p.z };
        g.image[s][3] = { p.x, 2 * D - p.y, p.z };
        g.image[s][4] = { p.x, p.y, -p.z };
        g.image[s][5] = { p.x, p.y, 2 * H - p.z };
    }
    return g;
}

// Woodworth's spherical-head interaural time difference for a lateral angle (radians, 0..pi/2).
inline double woodworthItd (double lateral)
{
    lateral = std::clamp (lateral, 0.0, kPi / 2);
    return kHeadRadius / kSpeedOfSound * (lateral + std::sin (lateral));
}

struct EarArrival
{
    double delay[2];   // seconds, left ear / right ear
    double gain[2];    // broadband gain
    double shadow[2];  // 0..1: fraction of the signal that is head-shadowed (low-passed)
};

// How a source at position p reaches each ear of a listener at l (facing +y).
inline EarArrival arrival (const Vec3& p, const Vec3& l, double refDistance)
{
    const double dx = p.x - l.x, dy = p.y - l.y, dz = p.z - l.z;
    const double r = std::max (0.1, std::sqrt (dx * dx + dy * dy + dz * dz));
    const double sLat = std::clamp (dx / r, -1.0, 1.0);        // sine of the lateral angle, + = right
    const double lat = std::asin (std::fabs (sLat));
    const double itd = woodworthItd (lat);
    const double base = r / kSpeedOfSound, g = refDistance / r;
    const int nearEar = sLat >= 0 ? 1 : 0, farEar = 1 - nearEar;
    EarArrival e;
    e.delay[nearEar] = base - 0.5 * itd; e.delay[farEar] = base + 0.5 * itd;
    const double s = std::fabs (sLat);
    e.gain[nearEar] = g * (1.0 + 0.12 * s);                   // slight near-ear boost
    e.gain[farEar] = g * (1.0 - 0.35 * s);                    // broadband level difference
    e.shadow[nearEar] = 0.0; e.shadow[farEar] = std::min (1.0, 1.15 * s);
    return e;
}

struct RoomSettings
{
    int room = 1;
    float angleDeg = 30.f, distance = 1.4f, mix = 0.35f;
    bool operator== (const RoomSettings& o) const { return room == o.room && same (angleDeg, o.angleDeg) && same (distance, o.distance) && same (mix, o.mix); }
    bool operator!= (const RoomSettings& o) const { return ! (*this == o); }
};

class SpeakerRoom
{
public:
    enum Bus { Bright = 0, Shadow = 1, Refl = 2 };
    struct Tap { int speaker, ear, bus; float delay, gain; };
    struct TapSet
    {
        std::vector<Tap> taps;
        float tailPredelay = 0, tailGain = 0, norm = 1, dampHz = 6000, rt60 = 0.3f, sizeFactor = 1;
    };

    static constexpr double kMaxDelaySeconds = 0.16;
    static constexpr int kFdn = 4;

    void prepare (double rate)
    {
        sr = rate;
        for (auto& d : in) { d.prepare ((int) (sr * kMaxDelaySeconds) + 8); d.clear(); }
        for (int i = 0; i < kFdn; ++i) { fdn[i].prepare ((int) (sr * 0.12) + 8); fdn[i].clear(); fdnLp[i].reset(); }
        for (auto& e : shadowLp) e.reset();
        for (auto& e : reflLp) e.reset();
        haveSet = false; fade = 0;
    }

    // Builds the taps for a setting. Delays are relative to the earliest arrival, so the room adds no latency.
    TapSet build (const RoomSettings& s) const
    {
        TapSet t;
        const Geometry g = makeGeometry (s.room, s.angleDeg, s.distance);
        const double ref = g.distance;
        struct Raw { int sp, ear, bus; double delay, gain; };
        std::vector<Raw> raw;
        double minDelay = 1e9, maxRefl = 0, directEnergy = 0, reflEnergy = 0, directSumOneEar = 0;
        for (int sp = 0; sp < 2; ++sp)
        {
            const EarArrival d = arrival (g.speaker[sp], g.listener, ref);
            for (int ear = 0; ear < 2; ++ear)
            {
                const double bright = d.gain[ear] * (1.0 - d.shadow[ear]), shadow = d.gain[ear] * d.shadow[ear];
                if (bright > 1e-6) raw.push_back ({ sp, ear, Bright, d.delay[ear], bright });
                if (shadow > 1e-6) raw.push_back ({ sp, ear, Shadow, d.delay[ear], shadow });
                minDelay = std::min (minDelay, d.delay[ear]);
                directEnergy += d.gain[ear] * d.gain[ear];
                if (ear == 0) directSumOneEar += d.gain[ear];
            }
            if (g.room.reflect <= 0.f) continue;
            for (int w = 0; w < 6; ++w)
            {
                const double rc = g.room.reflect * (w == 4 ? 0.8 : 1.0);   // floor: often rugs and desks
                const EarArrival e = arrival (g.image[sp][w], g.listener, ref);
                for (int ear = 0; ear < 2; ++ear)
                {
                    const double gn = rc * e.gain[ear] * (1.0 - 0.5 * e.shadow[ear]);
                    raw.push_back ({ sp, ear, Refl, e.delay[ear], gn });
                    maxRefl = std::max (maxRefl, e.delay[ear]);
                    reflEnergy += gn * gn;
                }
            }
        }
        const double cap = in[0].capacity() - 2;
        const double mix = std::clamp ((double) s.mix, 0.0, 1.0);
        for (auto& r : raw)
        {
            const double gain = r.bus == Refl ? r.gain * mix : r.gain;
            if (gain < 1e-7) continue;
            t.taps.push_back ({ r.sp, r.ear, r.bus, (float) std::min (cap, (r.delay - minDelay) * sr), (float) gain });
        }
        // The direct sound is normalised so a centred mono signal comes out at its input level;
        // the reflected and late energy are then compensated in loudness (power).
        const double tail = g.room.tailLevel * mix;
        const double extra = (mix * mix * reflEnergy + tail * tail * 2.0) / std::max (1e-9, directEnergy);
        t.norm = (float) (1.0 / std::max (1e-6, directSumOneEar) / std::sqrt (1.0 + extra));
        t.tailPredelay = (float) std::min (cap, (maxRefl - minDelay) * sr * 0.85);
        t.tailGain = (float) tail;
        t.dampHz = g.room.dampHz;
        t.rt60 = g.room.rt60;
        t.sizeFactor = (float) std::cbrt ((g.room.width * g.room.depth * g.room.height) / (5.5 * 7.0 * 3.2));
        return t;
    }

    void process (float* L, float* R, int n, const RoomSettings& s)
    {
        if (! haveSet) { sets[0] = build (s); active = 0; cur = s; haveSet = true; configureTail (sets[0]); }
        else if (fade == 0 && s != cur) { sets[1 - active] = build (s); cur = s; fade = fadeLen(); configureTail (sets[1 - active]); }
        for (int i = 0; i < n; ++i)
        {
            in[0].push (L[i]); in[1].push (R[i]);
            float bus[2][3] = {};
            const float w = fade > 0 ? (float) fade / (float) fadeLen() : 0.f;   // weight of the old set
            accumulate (sets[active], fade > 0 ? w : 1.f, bus);
            if (fade > 0) accumulate (sets[1 - active], 1.f - w, bus);
            const auto& ts = fade > 0 ? sets[1 - active] : sets[active];
            // late tail from the mono sum, pre-delayed to start after the early reflections
            const float tin = 0.5f * (in[0].read (ts.tailPredelay) + in[1].read (ts.tailPredelay));
            float tl = 0, tr = 0;
            tailTick (tin * ts.tailGain, tl, tr);
            float out[2];
            for (int ear = 0; ear < 2; ++ear)
                out[ear] = bus[ear][Bright] + shadowLp[ear].lp (bus[ear][Shadow]) + reflLp[ear].lp (bus[ear][Refl]);
            const float norm = fade > 0 ? sets[active].norm * w + sets[1 - active].norm * (1.f - w) : ts.norm;
            L[i] = (out[0] + tl) * norm;
            R[i] = (out[1] + tr) * norm;
            if (fade > 0 && --fade == 0) active = 1 - active;
        }
    }

    double tailSeconds() const { return haveSet ? (double) (fade > 0 ? sets[1 - active] : sets[active]).rt60 + 0.1 : 1.5; }

private:
    int fadeLen() const { return std::max (64, (int) (sr * 0.03)); }

    // When fading, sets[active] is the OLD set (weight w) and the other is the new one.
    void accumulate (const TapSet& t, float weight, float bus[2][3]) const
    {
        if (weight <= 0.f) return;
        for (const auto& tap : t.taps)
            bus[tap.ear][tap.bus] += weight * tap.gain * in[tap.speaker].read (tap.delay);
    }

    void configureTail (const TapSet& t)
    {
        static const double baseMs[kFdn] = { 29.7, 37.1, 41.1, 43.7 };
        for (int i = 0; i < kFdn; ++i)
        {
            fdnLen[i] = (float) std::min ((double) fdn[i].capacity() - 2, baseMs[i] * 0.001 * t.sizeFactor * sr);
            fdnG[i] = (float) std::pow (10.0, -3.0 * (fdnLen[i] / sr) / std::max (0.05f, t.rt60));
            fdnLp[i].setCutoff (t.dampHz * 0.8, sr);
        }
        for (int ear = 0; ear < 2; ++ear) { shadowLp[ear].setCutoff (1600.0, sr); reflLp[ear].setCutoff (t.dampHz, sr); }
        double gAvg = 0; for (float gi : fdnG) gAvg += gi; gAvg /= kFdn;
        fdnIn = (float) std::sqrt (std::max (0.0, 1.0 - gAvg * gAvg));
    }

    void tailTick (float x, float& outL, float& outR)
    {
        float d[kFdn];
        for (int i = 0; i < kFdn; ++i) d[i] = fdn[i].read (fdnLen[i]);
        outL = 0.7f * (d[0] - d[2]); outR = 0.7f * (d[1] - d[3]);
        const float sum = 0.5f * (d[0] + d[1] + d[2] + d[3]);   // Householder: I - 2/N * ones
        for (int i = 0; i < kFdn; ++i)
        {
            const float v = (d[i] - sum) * fdnG[i];
            fdn[i].push (fdnLp[i].lp (v) + x * fdnIn * (i % 2 ? -1.f : 1.f));
        }
    }

    double sr = 48000.0;
    DelayLine in[2];
    DelayLine fdn[kFdn];
    OnePole fdnLp[kFdn], shadowLp[2], reflLp[2];
    float fdnLen[kFdn] {}, fdnG[kFdn] {}, fdnIn = 0;
    TapSet sets[2];
    int active = 0, fade = 0;
    bool haveSet = false;
    RoomSettings cur;
};

//==============================================================================
// The whole chain: spatial stage (off / crossfeed / speaker room), then headphone correction.
enum class Mode { Off = 0, Crossfeed = 1, Room = 2 };

struct Settings
{
    Mode mode = Mode::Room;
    CorrectionSettings corr;
    float xfeedAmount = 0.4f, xfeedCutoff = 700.f;
    RoomSettings room;
    bool autoHeadroom = true;
    float outputDb = 0.f;
    bool mono = false, swap = false;
};

class Engine
{
public:
    void prepare (double rate, int maxBlock)
    {
        sr = rate;
        corr.prepare (rate); xfeed.prepare (rate); room.prepare (rate);
        (void) maxBlock;
        gain = -1.f;
    }
    void process (float* L, float* R, int n, const Settings& s)
    {
        corr.set (s.corr);
        const float headroomDb = s.autoHeadroom ? (float) -corr.maxBoost() : 0.f;
        const float target = std::pow (10.f, (s.outputDb + headroomDb) / 20.f);
        if (gain < 0.f) gain = target;
        if (s.swap) for (int i = 0; i < n; ++i) std::swap (L[i], R[i]);
        if (s.mono) for (int i = 0; i < n; ++i) L[i] = R[i] = 0.5f * (L[i] + R[i]);
        if (s.mode == Mode::Crossfeed) { xfeed.set (s.xfeedAmount, s.xfeedCutoff); xfeed.process (L, R, n); }
        else if (s.mode == Mode::Room) room.process (L, R, n, s.room);
        corr.process (L, R, n);
        const float k = 1.f - std::exp (-1.f / (0.02f * (float) sr));
        for (int i = 0; i < n; ++i) { gain += (target - gain) * k; L[i] *= gain; R[i] *= gain; }
        lastHeadroom = headroomDb;
    }
    float headroomDb() const { return lastHeadroom; }
    double tailSeconds() const { return room.tailSeconds(); }
    const Correction& correction() const { return corr; }

private:
    double sr = 48000.0;
    Correction corr;
    Crossfeed xfeed;
    SpeakerRoom room;
    float gain = -1.f, lastHeadroom = 0.f;
};
} // namespace hr
