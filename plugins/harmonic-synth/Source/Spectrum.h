#pragma once
// JUCE-free spectrum helpers: the built-in partial shapes, procedural resynthesis tables for the
// factory presets, text encoding for the saved state, and the spectral filter's response.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include "Params.h"

namespace hs
{
constexpr int kPartials = 64;
constexpr int kMaxFrames = 32;
using Spectrum = std::array<float, kPartials>;

// A resynthesis table: up to kMaxFrames spectra, one every frameSec seconds of the source sound.
struct Table
{
    int frames = 0;
    float frameSec = 0.05f;
    float f0 = 0;                                  // analysed pitch of the source (0 = procedural)
    std::vector<float> amps;                       // frames * kPartials
    float at (int frame, int n) const { return amps[(size_t) (frame * kPartials + n)]; }
};

// ---- built-in shapes --------------------------------------------------------------------------
enum Shape
{
    ShSine, ShSaw, ShSquare, ShTriangle, ShPulse25, ShOrgan, ShHollow, ShBright, ShSoft, ShStrings,
    ShBrass, ShVowelA, ShVowelE, ShVowelO, ShVowelU, ShBell, ShComb3, ShOctaves, ShFifths, NumShapes
};

inline const char* shapeName (int s)
{
    static const char* names[] = { "Sine", "Saw", "Square", "Triangle", "Pulse 25%", "Organ", "Hollow", "Bright", "Soft",
                                   "Strings", "Brass", "Vowel A", "Vowel E", "Vowel O", "Vowel U", "Bell", "Comb (no 3rds)",
                                   "Octaves", "Fifths" };
    return s >= 0 && s < NumShapes ? names[s] : "";
}

inline int findShape (const char* name)
{
    for (int s = 0; s < NumShapes; ++s) if (std::strcmp (shapeName (s), name) == 0) return s;
    return -1;
}

// Vowel formants (bass voice, centre Hz and level in dB), applied to harmonics of a 110 Hz voice.
inline void vowelShape (int which, Spectrum& a)
{
    static const float F[4][5] = { { 600, 1040, 2250, 2450, 2750 }, { 400, 1620, 2400, 2800, 3100 },
                                   { 400, 750, 2400, 2600, 2900 }, { 350, 600, 2400, 2675, 2950 } };
    static const float L[4][5] = { { 0, -7, -9, -9, -20 }, { 0, -12, -9, -12, -18 },
                                   { 0, -11, -21, -20, -40 }, { 0, -20, -32, -28, -36 } };
    static const float B[5] = { 70, 90, 110, 120, 130 };
    for (int n = 0; n < kPartials; ++n)
    {
        const float f = 110.f * (float) (n + 1);
        float v = 0;
        for (int k = 0; k < 5; ++k)
        {
            const float d = (f - F[which][k]) / B[k];
            v += std::pow (10.f, L[which][k] / 20.f) / std::sqrt (1.f + d * d);
        }
        a[(size_t) n] = v / std::sqrt ((float) (n + 1));
    }
}

inline void normalisePeak (float* a, int n)
{
    float m = 0;
    for (int i = 0; i < n; ++i) m = std::max (m, a[i]);
    if (m > 0) for (int i = 0; i < n; ++i) a[i] = std::min (1.f, a[i] / m);
}

inline Spectrum makeShape (int shape)
{
    Spectrum a {};
    for (int i = 0; i < kPartials; ++i)
    {
        const float n = (float) (i + 1);
        const bool odd = (i % 2) == 0;
        float v = 0;
        switch (shape)
        {
            case ShSine:     v = i == 0 ? 1.f : 0.f; break;
            case ShSaw:      v = 1.f / n; break;
            case ShSquare:   v = odd ? 1.f / n : 0.f; break;
            case ShTriangle: v = odd ? 1.f / (n * n) : 0.f; break;
            case ShPulse25:  v = std::fabs (std::sin (3.14159265f * n * 0.25f)) / n; break;
            case ShOrgan:
            {
                static const float bars[] = { 1.f, 0.75f, 0.6f, 0.55f, 0, 0.4f, 0, 0.35f };   // 8', 4', 2 2/3', 2', 1 3/5' off, 1 1/3', 1'
                v = i < 8 ? bars[i] : 0.f;
                break;
            }
            case ShHollow:   v = odd ? 1.f / std::pow (n, 1.2f) : 0.06f / n; break;
            case ShBright:   v = 1.f / std::sqrt (n); break;
            case ShSoft:     v = std::exp (-0.7f * (n - 1.f)); break;
            case ShStrings:  v = (1.f / n) * (0.55f + 0.45f * std::fabs (std::sin (n * 0.93f + 0.4f))); break;
            case ShBrass:    v = std::pow (n, -0.35f) * std::exp (-n / 14.f); break;
            case ShBell:
            {
                static const float p[] = { 1.f, 0.55f, 0.4f, 0, 0.45f, 0, 0.3f, 0.12f, 0, 0, 0.22f, 0, 0, 0.14f, 0, 0, 0, 0.08f };
                v = i < (int) (sizeof (p) / sizeof (p[0])) ? p[i] : 0.f;
                break;
            }
            case ShComb3:    v = (i + 1) % 3 == 0 ? 0.f : 1.f / n; break;
            case ShOctaves:  { const int k = i + 1; v = (k & (k - 1)) == 0 ? std::pow (0.7f, std::log2 (n)) : 0.f; break; }
            case ShFifths:   { const int k = i + 1; v = (k & (k - 1)) == 0 ? std::pow (0.7f, std::log2 (n))
                                                  : (k % 3 == 0 && ((k / 3) & (k / 3 - 1)) == 0) ? 0.6f * std::pow (0.7f, std::log2 (n)) : 0.f; break; }
            default: break;
        }
        a[(size_t) i] = v;
    }
    if (shape >= ShVowelA && shape <= ShVowelU) vowelShape (shape - ShVowelA, a);
    normalisePeak (a.data(), kPartials);
    return a;
}

// ---- procedural tables for factory presets ------------------------------------------------------
enum TableKind { TbPluck, TbSwell, TbVowels, TbSweep, TbBellStrike, TbBreath, NumTables };

inline const char* tableName (int t)
{
    static const char* names[] = { "Pluck", "Swell", "Vowels", "Sweep", "Bell Strike", "Breath" };
    return t >= 0 && t < NumTables ? names[t] : "";
}

inline Table makeTable (int kind)
{
    Table t;
    t.frames = kMaxFrames;
    t.frameSec = 0.08f;
    t.amps.assign ((size_t) (kMaxFrames * kPartials), 0.f);
    const Spectrum saw = makeShape (ShSaw), bell = makeShape (ShBell);
    Spectrum vow[4] = { makeShape (ShVowelA), makeShape (ShVowelO), makeShape (ShVowelU), makeShape (ShVowelE) };
    for (int k = 0; k < kMaxFrames; ++k)
    {
        const float x = (float) k / (float) (kMaxFrames - 1);
        for (int i = 0; i < kPartials; ++i)
        {
            const float n = (float) (i + 1);
            float v = 0;
            switch (kind)
            {
                case TbPluck:      v = saw[(size_t) i] * std::exp (-(float) k * (0.04f + 0.03f * n)) * std::exp (-0.06f * (float) k); t.frameSec = 0.06f; break;
                case TbSwell:      v = saw[(size_t) i] * std::exp (-(n - 1.f) * 0.9f * (1.f - x)) * (0.3f + 0.7f * x); t.frameSec = 0.1f; break;
                case TbVowels:
                {
                    const float pos = x * 4.f;
                    const int a = std::min (3, (int) pos), b = (a + 1) % 4;
                    const float f = pos - (float) a;
                    v = vow[a][(size_t) i] * (1.f - f) + vow[b][(size_t) i] * f;
                    t.frameSec = 0.12f;
                    break;
                }
                case TbSweep:
                {
                    const float c = 1.f + 30.f * (0.5f - 0.5f * std::cos (x * 6.2831853f));
                    const float d = (n - c) / 2.5f;
                    v = std::exp (-d * d) + 0.25f / n;
                    t.frameSec = 0.07f;
                    break;
                }
                case TbBellStrike: v = (bell[(size_t) i] + (i < 40 ? 0.15f / n : 0.f) * std::exp (-0.8f * (float) k)) * std::exp (-(float) k * 0.012f * n); t.frameSec = 0.12f; break;
                case TbBreath:
                {
                    // a breathy pad: odd partials fade in and out against the even ones
                    const float ph = x * 6.2831853f * 2.f;
                    v = saw[(size_t) i] * (i % 2 == 0 ? 0.6f + 0.4f * std::sin (ph) : 0.6f - 0.4f * std::sin (ph)) * std::exp (-(n - 1.f) * 0.05f);
                    t.frameSec = 0.1f;
                    break;
                }
                default: break;
            }
            t.amps[(size_t) (k * kPartials + i)] = std::max (0.f, v);
        }
    }
    normalisePeak (t.amps.data(), (int) t.amps.size());
    return t;
}

// ---- text encoding ------------------------------------------------------------------------------
inline std::string spectrumToString (const float* a, int n = kPartials)
{
    std::string s;
    char buf[24];
    for (int i = 0; i < n; ++i)
    {
        const float v = std::max (0.f, std::min (1.f, a[i]));
        if (v <= 0.f) std::snprintf (buf, sizeof (buf), "%s0", i ? " " : "");
        else std::snprintf (buf, sizeof (buf), "%s%.5g", i ? " " : "", (double) v);
        s += buf;
    }
    return s;
}

// Reads up to n numbers in 0..1; missing values are 0. Returns false if the text holds no numbers.
inline bool parseSpectrum (const char* text, float* out, int n = kPartials)
{
    for (int i = 0; i < n; ++i) out[i] = 0;
    if (text == nullptr) return false;
    if (const int sh = findShape (text); sh >= 0)
    {
        const auto a = makeShape (sh);
        for (int i = 0; i < n && i < kPartials; ++i) out[i] = a[(size_t) i];
        return true;
    }
    const char* p = text;
    int got = 0;
    while (*p && got < n)
    {
        char* end = nullptr;
        const double v = std::strtod (p, &end);
        if (end == p) { ++p; continue; }
        out[got++] = std::isfinite (v) ? (float) std::max (0.0, std::min (1.0, v)) : 0.f;
        p = end;
    }
    return got > 0;
}

// "frames frameSec f0 | v v v ..." (frames * kPartials values)
inline std::string tableToString (const Table& t)
{
    if (t.frames <= 0) return {};
    char head[64];
    std::snprintf (head, sizeof (head), "%d %.6g %.6g |", t.frames, (double) t.frameSec, (double) t.f0);
    return std::string (head) + " " + spectrumToString (t.amps.data(), t.frames * kPartials);
}

inline Table parseTable (const char* text)
{
    Table t;
    if (text == nullptr || *text == 0) return t;
    if (std::strncmp (text, "table:", 6) == 0)
    {
        for (int k = 0; k < NumTables; ++k) if (std::strcmp (text + 6, tableName (k)) == 0) return makeTable (k);
        return t;
    }
    const char* bar = std::strchr (text, '|');
    if (bar == nullptr) return t;
    int frames = 0; double sec = 0, f0 = 0;
    if (std::sscanf (text, "%d %lf %lf", &frames, &sec, &f0) < 2) return t;
    if (frames < 1 || frames > kMaxFrames || ! (sec > 0.001 && sec < 10.0)) return t;
    t.frames = frames; t.frameSec = (float) sec; t.f0 = std::isfinite (f0) ? (float) f0 : 0.f;
    t.amps.assign ((size_t) (frames * kPartials), 0.f);
    parseSpectrum (bar + 1, t.amps.data(), frames * kPartials);
    return t;
}

// ---- spectral filter ----------------------------------------------------------------------------
inline float filterQ (float reso) { return 0.707f + reso * reso * 9.3f; }

// Magnitude (linear) of the spectral filter at frequency f for cutoff fc. Low and high pass are
// 4-pole (two resonant 2-pole sections), band pass is 2-pole, comb puts peaks at multiples of fc.
inline float filterGain (int type, float fc, float reso, float f)
{
    if (type == FiltOff || f <= 0) return 1.f;
    const float x = f / fc;
    if (type == FiltComb)
    {
        const float c = 0.5f + 0.5f * std::cos (6.2831853f * x);
        return 0.06f + 0.94f * std::pow (c, 1.f + reso * 14.f);
    }
    const float q = filterQ (reso);
    const float x2 = x * x;
    if (type == FiltBP)
    {
        const float d = std::sqrt ((1.f - x2) * (1.f - x2) + x2 / (q * q));
        return (x / q) / d;
    }
    const float q2 = std::sqrt (q);
    const float d = std::sqrt ((1.f - x2) * (1.f - x2) + x2 / (q2 * q2));
    const float h = (type == FiltLP ? 1.f : x2) / d;
    return h * h * std::pow (q / 0.707f, -0.25f);
}

inline float filterGainDb (int type, float fc, float reso, float f)
{
    return 20.f * std::log10 (std::max (1e-9f, filterGain (type, fc, reso, f)));
}
} // namespace hs
