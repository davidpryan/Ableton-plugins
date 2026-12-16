#pragma once

// Shared helpers for the effects: smoothing, interpolated delay lines, biquads, small utilities.

#include "dsp/fx/FxRack.h"
#include <algorithm>
#include <atomic>
#include <cstdint>
#include <cmath>
#include <vector>

namespace tessera::fx
{

constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float pv (const float* v, PID p) noexcept { return v[idx (p)]; }
inline int pvInt (const float* v, PID p) noexcept { return (int) (v[idx (p)] + 0.5f); }
inline bool pvBool (const float* v, PID p) noexcept { return v[idx (p)] >= 0.5f; }
inline float dbToGain (float db) noexcept { return std::exp2 (db * 0.16609640474f); }
inline float gainToDb (float g) noexcept { return 6.0205999f * std::log2 (g); }
inline float wrap01 (float x) noexcept { return x - std::floor (x); }

/** Cheap tanh (Pade), accurate enough for soft limiting inside feedback loops. */
inline float fastTanh (float x) noexcept
{
    x = std::clamp (x, -4.5f, 4.5f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/** DJ-style mix: dry stays at unity until 50 %, wet reaches unity at 50 %. */
inline void djMix (float mix, float& dryGain, float& wetGain) noexcept
{
    dryGain = std::min (1.0f, 2.0f * (1.0f - mix));
    wetGain = std::min (1.0f, 2.0f * mix);
}

/** One-pole parameter smoother. */
struct Smooth
{
    float v = 0, t = 0, a = 1;
    void setup (double rate, float ms) noexcept { a = 1.0f - std::exp (-1.0f / (0.001f * ms * (float) rate)); }
    void snap (float x) noexcept { v = t = x; }
    void set (float x) noexcept { t = x; }
    float next() noexcept { v += a * (t - v); return v; }
};

struct StereoPtrs { float* l; float* r; };
inline StereoPtrs channels (juce::AudioBuffer<float>& b, int start) noexcept
{
    return { b.getWritePointer (0, start), b.getWritePointer (1, start) };
}

/** Circular delay line with cubic (Hermite) interpolation. Read before write for feedback loops:
    read (d) returns the signal d samples before the *next* write (d >= 2 for the cubic path). */
struct DelayLine
{
    std::vector<float> buf;
    unsigned mask = 0, w = 0;

    void prepare (int maxSamples)
    {
        unsigned n = 16;
        while ((int) n < maxSamples + 8) n <<= 1;
        buf.assign (n, 0.0f);
        mask = n - 1;
        w = 0;
    }
    void clear() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    int capacity() const noexcept { return (int) buf.size(); }
    void write (float x) noexcept { buf[w] = x; w = (w + 1) & mask; }

    float readInt (int d) const noexcept { return buf[(w - (unsigned) d) & mask]; }

    float read (float d) const noexcept
    {
        d = std::clamp (d, 2.0f, (float) (mask - 4));
        const int ip = (int) d;
        const float t = d - (float) ip;
        const unsigned b = w - (unsigned) ip;
        const float xm1 = buf[(b + 1) & mask], x0 = buf[b & mask], x1 = buf[(b - 1) & mask], x2 = buf[(b - 2) & mask];
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }
};

/** Schroeder allpass with a fixed integer delay. */
struct Allpass
{
    std::vector<float> buf;
    int pos = 0;
    float g = 0.6f;
    void prepare (int len, float gain) { buf.assign ((size_t) std::max (1, len), 0.0f); pos = 0; g = gain; }
    void clear() noexcept { std::fill (buf.begin(), buf.end(), 0.0f); }
    float process (float x) noexcept
    {
        const float d = buf[(size_t) pos];
        const float v = x - g * d;
        buf[(size_t) pos] = v;
        if (++pos >= (int) buf.size()) pos = 0;
        return d + g * v;
    }
};

/** RBJ cookbook biquad, transposed direct form II, up to 2 channels. */
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1[2] {}, z2[2] {};

    void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    float process (int ch, float x) noexcept
    {
        const float y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }
    void set (double nb0, double nb1, double nb2, double na0, double na1, double na2) noexcept
    {
        const double i = 1.0 / na0;
        b0 = (float) (nb0 * i); b1 = (float) (nb1 * i); b2 = (float) (nb2 * i);
        a1 = (float) (na1 * i); a2 = (float) (na2 * i);
    }
    static double clampF (double sr, double f) noexcept { return std::clamp (f, 10.0, sr * 0.49); }

    void setLowpass (double sr, double f, double q) noexcept
    {
        const double w = 2.0 * 3.14159265358979 * clampF (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set ((1 - c) * 0.5, 1 - c, (1 - c) * 0.5, 1 + al, -2 * c, 1 - al);
    }
    void setHighpass (double sr, double f, double q) noexcept
    {
        const double w = 2.0 * 3.14159265358979 * clampF (sr, f) / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set ((1 + c) * 0.5, -(1 + c), (1 + c) * 0.5, 1 + al, -2 * c, 1 - al);
    }
    void setPeak (double sr, double f, double gainDb, double q) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * 3.14159265358979 * clampF (sr, f) / sr;
        const double c = std::cos (w), al = std::sin (w) / (2.0 * q);
        set (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void setLowShelf (double sr, double f, double gainDb, double q = 0.7071) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * 3.14159265358979 * clampF (sr, f) / sr;
        const double c = std::cos (w), s = std::sin (w), al = s / (2.0 * q), t = 2.0 * std::sqrt (A) * al;
        set (A * ((A + 1) - (A - 1) * c + t), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - t),
            (A + 1) + (A - 1) * c + t, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - t);
    }
    void setHighShelf (double sr, double f, double gainDb, double q = 0.7071) noexcept
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * 3.14159265358979 * clampF (sr, f) / sr;
        const double c = std::cos (w), s = std::sin (w), al = s / (2.0 * q), t = 2.0 * std::sqrt (A) * al;
        set (A * ((A + 1) + (A - 1) * c + t), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - t),
            (A + 1) - (A - 1) * c + t, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - t);
    }
};

/** One-pole lowpass coefficient for cutoff f. */
inline float onePoleCoef (double sr, float f) noexcept
{
    return 1.0f - std::exp (-kTwoPi * std::min (f, (float) (sr * 0.49)) / (float) sr);
}

/** First-order DC blocker. */
struct DcBlock
{
    float x1 = 0, y1 = 0, r = 0.999f;
    void setup (double sr, float hz) noexcept { r = std::exp (-kTwoPi * hz / (float) sr); }
    void reset() noexcept { x1 = y1 = 0; }
    float process (float x) noexcept
    {
        const float y = x - x1 + r * y1;
        x1 = x; y1 = y;
        return y;
    }
};

/** Fast xorshift noise in [-1, 1). */
struct Noise
{
    uint32_t s = 22222u;
    float next() noexcept
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (float) (int32_t) s * (1.0f / 2147483648.0f);
    }
};

} // namespace tessera::fx
