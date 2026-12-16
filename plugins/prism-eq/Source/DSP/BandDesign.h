#pragma once
// Band model + filter design for Prism EQ. No JUCE dependency.
// Every band is described as a list of analog prototype sections (normalised so the corner is at 1 rad/s),
// which can be (a) bilinear-transformed to biquads for the IIR paths, or (b) evaluated exactly in the
// analog domain, which is what the linear-phase path and the "natural" curves use (no HF cramping).
#include <algorithm>
#include <cmath>
#include <complex>

namespace prism
{
constexpr int kBands = 24;
constexpr double kPi = 3.14159265358979323846;

enum class BandType { Bell, LowShelf, HighShelf, LowCut, HighCut, Notch, BandPass, TiltShelf, FlatTilt, AllPass };
constexpr int kNumTypes = 10;
enum class Place { Stereo, Left, Right, Mid, Side };
enum class DynKind { Off, Dynamic, Spectral };

inline const char* typeName (int t)
{
    static const char* n[] = { "Bell", "Low Shelf", "High Shelf", "Low Cut", "High Cut", "Notch", "Band Pass", "Tilt Shelf", "Flat Tilt", "All Pass" };
    return n[std::clamp (t, 0, kNumTypes - 1)];
}
constexpr int kNumSlopes = 9;
inline const char* slopeName (int s)
{
    static const char* n[] = { "6 dB/oct", "12 dB/oct", "18 dB/oct", "24 dB/oct", "36 dB/oct", "48 dB/oct", "72 dB/oct", "96 dB/oct", "Brickwall" };
    return n[std::clamp (s, 0, kNumSlopes - 1)];
}
inline int slopeOrder (int idx)
{
    static const int o[] = { 1, 2, 3, 4, 6, 8, 12, 16, 16 };
    return o[std::clamp (idx, 0, kNumSlopes - 1)];
}
inline const char* placeName (int p)
{
    static const char* n[] = { "Stereo", "Left", "Right", "Mid", "Side" };
    return n[std::clamp (p, 0, 4)];
}

struct BandParams
{
    bool on = false;
    BandType type = BandType::Bell;
    float freq = 1000.f, gainDb = 0.f, q = 1.f;
    int slope = 3;
    Place place = Place::Stereo;
    DynKind dyn = DynKind::Off;
    float thr = -30.f;     // dB (or offset+40 dB when autoThr)
    float range = -6.f;    // dB, movement of the band gain when the detector is "active"
    float atk = 10.f, rel = 120.f;   // ms
    bool below = false;    // act when level is BELOW the threshold instead of above
    bool autoThr = false;
    bool extSc = false;    // detector fed from the external sidechain
};

inline bool typeHasGain (BandType t)
{
    return t == BandType::Bell || t == BandType::LowShelf || t == BandType::HighShelf || t == BandType::TiltShelf || t == BandType::FlatTilt;
}
inline bool typeHasSlope (BandType t)
{
    return t == BandType::LowCut || t == BandType::HighCut || t == BandType::BandPass;
}

struct Section
{
    double n[3] { 1, 0, 0 };   // coefficients of s^0, s^1, s^2 (numerator), s normalised to the corner
    double d[3] { 1, 0, 0 };
    double f = 1000.0;         // corner (Hz)
};
constexpr int kMaxSections = 16;
struct SectionList
{
    Section s[kMaxSections];
    int count = 0;
    bool brickwall = false;
    void add (const Section& x) { if (count < kMaxSections) s[count++] = x; }
};

struct Biquad { double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0; };

inline Biquad toDigital (const Section& sec, double fs)
{
    const double fc = std::clamp (sec.f, 1.0, 0.4985 * fs);
    const double K = 1.0 / std::tan (kPi * fc / fs);
    const double K2 = K * K;
    const double nb0 = sec.n[0] + sec.n[1] * K + sec.n[2] * K2;
    const double nb1 = 2.0 * (sec.n[0] - sec.n[2] * K2);
    const double nb2 = sec.n[0] - sec.n[1] * K + sec.n[2] * K2;
    const double da0 = sec.d[0] + sec.d[1] * K + sec.d[2] * K2;
    const double da1 = 2.0 * (sec.d[0] - sec.d[2] * K2);
    const double da2 = sec.d[0] - sec.d[1] * K + sec.d[2] * K2;
    const double inv = 1.0 / da0;
    return { nb0 * inv, nb1 * inv, nb2 * inv, da1 * inv, da2 * inv };
}

inline double digitalMagSq (const Biquad& b, double w)
{
    const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
    const auto num = b.b0 + b.b1 * z1 + b.b2 * z2;
    const auto den = 1.0 + b.a1 * z1 + b.a2 * z2;
    return std::norm (num) / std::max (1e-30, std::norm (den));
}

inline double analogMagSq (const Section& s, double f)
{
    const double x = f / s.f;
    const double x2 = x * x;
    // N(jx) = (n0 - n2 x^2) + j n1 x
    const double nr = s.n[0] - s.n[2] * x2, ni = s.n[1] * x;
    const double dr = s.d[0] - s.d[2] * x2, di = s.d[1] * x;
    return (nr * nr + ni * ni) / std::max (1e-30, dr * dr + di * di);
}

namespace detail
{
inline Section tilt1 (double fc, double R)  // first-order tilt: gain 1/sqrt(R) at DC, sqrt(R) at HF
{
    Section s; s.f = fc;
    const double r = std::sqrt (R);
    s.n[0] = 1; s.n[1] = r; s.n[2] = 0;
    s.d[0] = r; s.d[1] = 1; s.d[2] = 0;
    return s;
}
inline void butterSections (SectionList& out, bool highpass, double f, int order, double qRes)
{
    const int pairs = order / 2;
    if (order & 1)
    {
        Section s; s.f = f;
        if (highpass) { s.n[1] = 1; s.n[0] = 0; s.d[0] = 1; s.d[1] = 1; }
        else          { s.n[0] = 1; s.d[0] = 1; s.d[1] = 1; }
        s.n[2] = 0; s.d[2] = 0;
        out.add (s);
    }
    for (int k = 1; k <= pairs; ++k)
    {
        double q = 1.0 / (2.0 * std::cos (kPi * (2.0 * k - 1.0) / (2.0 * order)));
        if (k == pairs) q *= qRes;
        Section s; s.f = f;
        if (highpass) { s.n[0] = 0; s.n[1] = 0; s.n[2] = 1; }
        else          { s.n[0] = 1; s.n[1] = 0; s.n[2] = 0; }
        s.d[0] = 1; s.d[1] = 1.0 / q; s.d[2] = 1;
        out.add (s);
    }
}
constexpr int kFlatStages = 7;
constexpr double kFlatCal = 3.84;  // per-stage dB per dB of "gain" so that f0/4 -> f0*4 spans about `gain` dB
} // namespace detail

// Gain-per-stage calibration is verified in the engine test.
inline SectionList designBand (const BandParams& p, double gainDb)
{
    SectionList L;
    const double f = std::max (1.0, (double) p.freq);
    const double q = std::max (0.02, (double) p.q);
    const double A = std::pow (10.0, gainDb / 40.0);
    Section s; s.f = f;
    switch (p.type)
    {
        case BandType::Bell:
            s.n[0] = 1; s.n[1] = A / q; s.n[2] = 1;
            s.d[0] = 1; s.d[1] = 1.0 / (A * q); s.d[2] = 1;
            L.add (s); break;
        case BandType::LowShelf:
        {
            const double sA = std::sqrt (A);
            s.n[0] = A * A; s.n[1] = A * sA / q; s.n[2] = A;
            s.d[0] = 1;     s.d[1] = sA / q;     s.d[2] = A;
            L.add (s); break;
        }
        case BandType::HighShelf:
        {
            const double sA = std::sqrt (A);
            s.n[0] = A;     s.n[1] = A * sA / q; s.n[2] = A * A;
            s.d[0] = A;     s.d[1] = sA / q;     s.d[2] = 1;
            L.add (s); break;
        }
        case BandType::LowCut:
        case BandType::HighCut:
        {
            const int order = slopeOrder (p.slope);
            L.brickwall = (p.slope == kNumSlopes - 1);
            detail::butterSections (L, p.type == BandType::LowCut, f, order, std::max (0.1, q / 0.70710678));
            break;
        }
        case BandType::Notch:
            s.n[0] = 1; s.n[1] = 0; s.n[2] = 1; s.d[0] = 1; s.d[1] = 1.0 / q; s.d[2] = 1;
            L.add (s); break;
        case BandType::BandPass:
        {
            const int cnt = std::max (1, slopeOrder (p.slope) / 2);
            for (int i = 0; i < cnt; ++i)
            {
                Section b; b.f = f;
                b.n[0] = 0; b.n[1] = 1.0 / q; b.n[2] = 0;
                b.d[0] = 1; b.d[1] = 1.0 / q; b.d[2] = 1;
                L.add (b);
            }
            break;
        }
        case BandType::TiltShelf:
            L.add (detail::tilt1 (f, std::pow (10.0, gainDb / 20.0)));
            break;
        case BandType::FlatTilt:
        {
            const double per = std::pow (10.0, (gainDb / detail::kFlatCal) / 20.0);
            for (int i = 0; i < detail::kFlatStages; ++i)
                L.add (detail::tilt1 (f * std::pow (2.0, i - detail::kFlatStages / 2), per));
            break;
        }
        case BandType::AllPass:
            s.n[0] = 1; s.n[1] = -1.0 / q; s.n[2] = 1; s.d[0] = 1; s.d[1] = 1.0 / q; s.d[2] = 1;
            L.add (s); break;
    }
    return L;
}

// Magnitude (dB) of a band. analog=true: ideal analog prototype (no cramping). false: digital biquads at fs.
inline double listMagDb (const SectionList& L, double f, double fs, bool analog)
{
    double acc = 1.0;
    for (int i = 0; i < L.count; ++i)
    {
        if (analog) acc *= analogMagSq (L.s[i], f);
        else
        {
            const Biquad b = toDigital (L.s[i], fs);
            acc *= digitalMagSq (b, 2.0 * kPi * std::min (f, 0.4999 * fs) / fs);
        }
    }
    return 10.0 * std::log10 (std::max (1e-30, acc));
}
} // namespace prism
