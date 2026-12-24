#pragma once
// Small DSP building blocks used across the Vox Machine engine.

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>

namespace vm::dsp
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float gainToDb (float g) { return 20.0f * std::log10 (std::max (g, 1.0e-9f)); }
inline float clampf (float x, float lo, float hi) { return std::min (hi, std::max (lo, x)); }
// NaN/Inf test that survives -ffast-math (which lets std::isfinite fold to true).
inline bool isFinite (float x)
{
    uint32_t u;
    std::memcpy (&u, &x, sizeof u);
    return (u & 0x7f800000u) != 0x7f800000u;
}
inline float flushDenorm (float x) { return std::fabs (x) < 1.0e-20f ? 0.0f : x; }

// One-pole smoothing coefficient for a time constant in ms.
inline float onePoleCoef (float ms, double sr)
{
    if (ms <= 0.0f) return 0.0f;
    return std::exp (-1.0f / (0.001f * ms * (float) sr));
}

// Biquad in transposed direct form II with RBJ cookbook designs.
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }

    inline float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }

    void setNormalised (float B0, float B1, float B2, float A0, float A1, float A2)
    {
        const float inv = 1.0f / A0;
        b0 = B0 * inv; b1 = B1 * inv; b2 = B2 * inv; a1 = A1 * inv; a2 = A2 * inv;
    }

    // Band-pass with 0 dB peak gain.
    void bandPass (double sr, float hz, float q)
    {
        hz = clampf (hz, 10.0f, 0.49f * (float) sr);
        const float w = kTwoPi * hz / (float) sr, alpha = std::sin (w) / (2.0f * q), c = std::cos (w);
        setNormalised (alpha, 0.0f, -alpha, 1.0f + alpha, -2.0f * c, 1.0f - alpha);
    }
    void highPass (double sr, float hz, float q)
    {
        hz = clampf (hz, 10.0f, 0.49f * (float) sr);
        const float w = kTwoPi * hz / (float) sr, alpha = std::sin (w) / (2.0f * q), c = std::cos (w);
        setNormalised ((1.0f + c) * 0.5f, -(1.0f + c), (1.0f + c) * 0.5f, 1.0f + alpha, -2.0f * c, 1.0f - alpha);
    }
    void lowPass (double sr, float hz, float q)
    {
        hz = clampf (hz, 10.0f, 0.49f * (float) sr);
        const float w = kTwoPi * hz / (float) sr, alpha = std::sin (w) / (2.0f * q), c = std::cos (w);
        setNormalised ((1.0f - c) * 0.5f, 1.0f - c, (1.0f - c) * 0.5f, 1.0f + alpha, -2.0f * c, 1.0f - alpha);
    }
};

// Fast, deterministic white noise in [-1, 1).
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    explicit Rng (uint32_t seed = 0x9E3779B9u) : s (seed ? seed : 1u) {}
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float bipolar() { return (float) (int32_t) next() * (1.0f / 2147483648.0f); }
    inline float unipolar() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }
};

// PolyBLEP residual for band-limited saw/square edges.
inline float polyBlep (float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}

// DC blocker (first-order high-pass around 10 Hz).
struct DcBlocker
{
    float r = 0.9995f, x1 = 0, y1 = 0;
    void prepare (double sr) { r = 1.0f - (kTwoPi * 10.0f / (float) sr); reset(); }
    void reset() { x1 = y1 = 0; }
    inline float process (float x) { const float y = x - x1 + r * y1; x1 = x; y1 = flushDenorm (y); return y1; }
};
} // namespace vm::dsp
