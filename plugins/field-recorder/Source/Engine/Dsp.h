#pragma once
// Small JUCE-free DSP helpers for the Field Recorder engine.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace fr
{
constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float clampf (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float dbToGain (float db) { return std::pow (10.f, db / 20.f); }
inline float lerpf (float a, float b, float t) { return a + (b - a) * t; }

// xorshift32: deterministic, so a seed always gives the same scene.
struct Rng
{
    uint32_t s = 2463534242u;
    void seed (uint32_t v)
    {
        s = v * 2654435761u + 0x9E3779B9u;
        if (s == 0) s = 1;
        for (int i = 0; i < 8; ++i) next();
    }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }          // [0,1)
    float bi() { return uni() * 2.f - 1.f; }                                         // [-1,1)
    float range (float a, float b) { return a + (b - a) * uni(); }
    float expo (float mean) { return -mean * std::log (1.f - uni() * 0.9999f); }     // exponential, mean given
    int index (int n) { return (int) (next() % (uint32_t) n); }
};

struct OnePole
{
    float a = 0.f, z = 0.f;
    void setCutoff (float fc, float sr) { a = 1.f - std::exp (-kTwoPi * clampf (fc, 1.f, sr * 0.45f) / sr); }
    void setTimeSeconds (float t, float sr) { a = 1.f - std::exp (-1.f / (std::max (t, 1e-4f) * sr)); }
    float lp (float x) { z += a * (x - z); return z; }
    float hp (float x) { return x - lp (x); }
    void reset() { z = 0.f; }
};

// Zavalishin TPT state-variable filter. process() returns a unity-peak band-pass.
struct Svf
{
    float g = 0.1f, k = 1.f, a1 = 0.f, a2 = 0.f, a3 = 0.f, ic1 = 0.f, ic2 = 0.f;
    float lo = 0.f, hi = 0.f;
    void set (float fc, float q, float sr)
    {
        g = std::tan (kPi * clampf (fc, 20.f, sr * 0.45f) / sr);
        k = 1.f / std::max (q, 0.05f);
        a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    float process (float x)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
        lo = v2; hi = x - k * v1 - v2;
        return k * v1;
    }
    void reset() { ic1 = ic2 = lo = hi = 0.f; }
};

struct Biquad
{
    float b0 = 1.f, b1 = 0.f, b2 = 0.f, a1 = 0.f, a2 = 0.f, z1 = 0.f, z2 = 0.f;
    void reset() { z1 = z2 = 0.f; }
    void setLowPass (float sr, float fc, float q = 0.7071f) { calc (sr, fc, q, false); }
    void setHighPass (float sr, float fc, float q = 0.7071f) { calc (sr, fc, q, true); }
    float process (float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
private:
    void calc (float sr, float fc, float q, bool hp)
    {
        const float w = kTwoPi * clampf (fc, 5.f, sr * 0.45f) / sr, c = std::cos (w), al = std::sin (w) / (2.f * q), a0 = 1.f + al;
        if (hp) { b0 = (1.f + c) * 0.5f / a0; b1 = -(1.f + c) / a0; b2 = b0; }
        else    { b0 = (1.f - c) * 0.5f / a0; b1 = (1.f - c) / a0;  b2 = b0; }
        a1 = -2.f * c / a0; a2 = (1.f - al) / a0;
    }
};

// Paul Kellet's economy pink filter
struct PinkNoise
{
    float b0 = 0, b1 = 0, b2 = 0, b3 = 0, b4 = 0, b5 = 0, b6 = 0;
    float process (float w)
    {
        b0 = 0.99886f * b0 + w * 0.0555179f; b1 = 0.99332f * b1 + w * 0.0750759f;
        b2 = 0.96900f * b2 + w * 0.1538520f; b3 = 0.86650f * b3 + w * 0.3104856f;
        b4 = 0.55000f * b4 + w * 0.5329522f; b5 = -0.7616f * b5 - w * 0.0168980f;
        const float y = b0 + b1 + b2 + b3 + b4 + b5 + b6 + w * 0.5362f;
        b6 = w * 0.115926f;
        return y * 0.11f;
    }
    void reset() { b0 = b1 = b2 = b3 = b4 = b5 = b6 = 0.f; }
};

struct BrownNoise
{
    float z = 0.f;
    float process (float w) { z = (z + 0.02f * w) / 1.02f; return z * 3.5f; }
    void reset() { z = 0.f; }
};

// slow random control signal with roughly unit standard deviation
struct SlowNoise
{
    OnePole lp;
    float scale = 1.f;
    void set (float hz, float sr)
    {
        lp.setCutoff (hz, sr);
        scale = std::sqrt (3.f * (2.f - lp.a) / lp.a);   // uniform noise has variance 1/3; a one-pole lowpass scales it by a/(2-a)
    }
    float process (Rng& r) { return lp.lp (r.bi()) * scale; }
    void reset() { lp.reset(); }
};

inline void equalPowerPan (float pos01, float& gl, float& gr)
{
    const float a = clampf (pos01, 0.f, 1.f) * kPi * 0.5f;
    gl = std::cos (a); gr = std::sin (a);
}
} // namespace fr
