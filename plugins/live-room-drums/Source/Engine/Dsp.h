// Small DSP building blocks. Pure C++, no JUCE.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace lrd
{
constexpr double kPi = 3.14159265358979323846;
constexpr float kPiF = 3.14159265f;

inline float dbToGain(float db) { return db <= -59.9f ? 0.0f : std::pow(10.0f, db * 0.05f); }
inline float gainToDb(float g) { return g <= 1.0e-6f ? -120.0f : 20.0f * std::log10(g); }
inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float softClip(float x) { return x / (1.0f + std::abs(x) * 0.28f); }
inline float fastTanh(float x)
{
    x = clampf(x, -4.5f, 4.5f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
// T60 in seconds -> per-sample multiplier
inline float t60ToCoef(float t60, float sr) { return t60 <= 0.0f ? 0.0f : std::exp(-6.9078f / (t60 * sr)); }

struct Rng
{
    uint32_t s = 0x9E3779B9u;
    void seed(uint32_t v) { s = v ? v : 0x1234567u; }
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); } // [0,1)
    float bi() { return uni() * 2.0f - 1.0f; }                           // [-1,1)
};

// Two-pole resonator (damped sinusoid). Impulse response peak ~= input amplitude.
struct Resonator
{
    float a1 = 0, a2 = 0, g = 0, y1 = 0, y2 = 0;
    void set(float freq, float t60, float sr)
    {
        freq = clampf(freq, 10.0f, sr * 0.47f);
        const float w = 2.0f * kPiF * freq / sr;
        const float r = t60ToCoef(t60, sr);
        a1 = 2.0f * r * std::cos(w);
        a2 = r * r;
        g = std::sin(w);
    }
    // keep the current decay but move the frequency (for pitch glides)
    void setFreqKeepDecay(float freq, float sr)
    {
        freq = clampf(freq, 10.0f, sr * 0.47f);
        const float w = 2.0f * kPiF * freq / sr;
        const float r = std::sqrt(std::max(a2, 0.0f));
        a1 = 2.0f * r * std::cos(w);
        g = std::sin(w);
    }
    void reset() { y1 = y2 = 0; }
    inline float tick(float x)
    {
        const float y = a1 * y1 - a2 * y2 + g * x;
        y2 = y1; y1 = y;
        return y;
    }
};

struct OnePoleLP
{
    float a = 1, z = 0;
    void set(float freq, float sr) { a = 1.0f - std::exp(-2.0f * kPiF * clampf(freq, 5.0f, sr * 0.49f) / sr); }
    void reset(float v = 0) { z = v; }
    inline float tick(float x) { z += a * (x - z); return z; }
};

// TPT state-variable filter: low, band and high outputs from one tick.
struct Svf
{
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    float lp = 0, bp = 0, hp = 0;
    void set(float freq, float q, float sr)
    {
        g = std::tan(kPiF * clampf(freq, 10.0f, sr * 0.48f) / sr);
        k = 1.0f / std::max(q, 0.05f);
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0; }
    inline void tick(float x)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
};

// Tilt EQ around ~900 Hz: tone -1..1 gives about -6..+6 dB at the extremes.
struct Tilt
{
    OnePoleLP split;
    float lo = 1, hi = 1;
    void set(float tone, float sr)
    {
        split.set(900.0f, sr);
        const float db = tone * 6.0f;
        lo = dbToGain(-db * 0.5f);
        hi = dbToGain(db * 0.5f);
    }
    void reset() { split.reset(); }
    inline float tick(float x) { const float l = split.tick(x); return l * lo + (x - l) * hi; }
};

// Feed-forward compressor with soft knee. amount 0..1 maps to threshold, ratio and makeup.
struct Compressor
{
    float env = 0, atk = 0, rel = 0, thrDb = 0, ratio = 1, makeup = 1, knee = 6;
    bool active = false;
    float lastGr = 0; // dB, for meters
    void setAmount(float amount, float sr, float attackMs, float releaseMs, float maxRatio, float minThrDb)
    {
        active = amount > 0.001f;
        thrDb = amount * minThrDb; // 0 .. minThrDb
        ratio = 1.0f + amount * (maxRatio - 1.0f);
        makeup = dbToGain(-thrDb * (1.0f - 1.0f / ratio) * 0.55f);
        atk = std::exp(-1.0f / (attackMs * 0.001f * sr));
        rel = std::exp(-1.0f / (releaseMs * 0.001f * sr));
    }
    void reset() { env = 0; lastGr = 0; }
    inline float gainFor(float detector)
    {
        const float x = std::abs(detector);
        env = x > env ? atk * env + (1.0f - atk) * x : rel * env + (1.0f - rel) * x;
        const float db = gainToDb(env);
        const float over = db - thrDb;
        float gr = 0;
        if (over > knee * 0.5f) gr = over * (1.0f - 1.0f / ratio);
        else if (over > -knee * 0.5f) { const float t = over + knee * 0.5f; gr = (1.0f - 1.0f / ratio) * t * t / (2.0f * knee); }
        lastGr = gr;
        return dbToGain(-gr) * makeup;
    }
};

// Fractional delay line (linear interpolation).
struct DelayLine
{
    std::vector<float> buf;
    int w = 0, mask = 0;
    void init(int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 2) n <<= 1;
        buf.assign((size_t) n, 0.0f);
        mask = n - 1;
        w = 0;
    }
    void reset() { std::fill(buf.begin(), buf.end(), 0.0f); w = 0; }
    inline void push(float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // d in samples, >= 1 means "written d samples ago"
    inline float read(float d) const
    {
        const float rp = (float) w - d;
        const int i0 = (int) std::floor(rp);
        const float f = rp - (float) i0;
        const float a = buf[(size_t) (i0 & mask)], b = buf[(size_t) ((i0 + 1) & mask)];
        return a + (b - a) * f;
    }
    inline float readInt(int d) const { return buf[(size_t) ((w - d) & mask)]; }
};
} // namespace lrd
