#pragma once
#include <vector>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <complex>

namespace bloom
{
constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float clampf (float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }
inline float flushDenormal (float x) { return std::fabs (x) < 1.0e-20f ? 0.0f : x; }

// Soft limiter used inside feedback loops: identity below 1, smooth saturation above.
inline float loopSat (float x)
{
    const float a = std::fabs (x);
    if (a <= 1.0f) return x;
    const float y = 1.0f + std::tanh (a - 1.0f);
    return x < 0 ? -y : y;
}

// Cheap sine, phase in [0,1)
inline float fastSin (float ph)
{
    float x = ph - 0.5f;                       // [-0.5,0.5)
    float y = 8.0f * x - 16.0f * x * std::fabs (x); // parabola approximating -sin(2*pi*ph)
    y = 0.225f * (y * std::fabs (y) - y) + y;
    return -y;
}

struct Smoother
{
    float v = 0, coef = 0.001f;
    void setTime (float seconds, double sr) { coef = 1.0f - std::exp (-1.0f / (std::max (1.0e-4f, seconds) * (float) sr)); }
    void snap (float x) { v = x; }
    inline float tick (float target) { v += coef * (target - v); return v; }
};

struct DelayLine
{
    std::vector<float> buf;
    int mask = 0, w = 0;
    void init (int maxSamples)
    {
        int n = 4;
        while (n < maxSamples + 8) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1; w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    inline void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // d = 0 -> most recently pushed sample
    inline float readInt (int d) const { return buf[(size_t) ((w - 1 - d) & mask)]; }
    // 4-point Hermite, d >= 1
    inline float read (float d) const
    {
        const int di = (int) d;
        const float f = d - (float) di;
        const int idx = w - 1 - di;
        const float ym1 = buf[(size_t) ((idx + 1) & mask)];
        const float y0  = buf[(size_t) ((idx)     & mask)];
        const float y1  = buf[(size_t) ((idx - 1) & mask)];
        const float y2  = buf[(size_t) ((idx - 2) & mask)];
        const float c1 = 0.5f * (y1 - ym1);
        const float c2 = ym1 - 2.5f * y0 + 2.0f * y1 - 0.5f * y2;
        const float c3 = 0.5f * (y2 - ym1) + 1.5f * (y0 - y1);
        return ((c3 * f + c2) * f + c1) * f + y0;
    }
};

// Schroeder allpass, fixed integer delay
struct Allpass
{
    DelayLine d; int len = 1; float g = 0.5f;
    void init (int n) { len = std::max (1, n); d.init (len + 2); }
    void clear() { d.clear(); }
    inline float process (float x)
    {
        const float z = d.readInt (len - 1);
        const float v = x - g * z;
        d.push (v);
        return g * v + z;
    }
};

// Allpass with modulated (float) delay; used in the plate tank
struct ModAllpass
{
    DelayLine d; float g = 0.5f;
    void init (int maxLen) { d.init (maxLen + 64); }
    void clear() { d.clear(); }
    inline float process (float x, float delaySamples)
    {
        const float z = d.read (delaySamples);
        const float v = x - g * z;
        d.push (v);
        return g * v + z;
    }
};

struct OnePole
{
    float a = 0, z = 0;
    void setCutoff (float fc, double sr) { a = std::exp (-kTwoPi * clampf (fc, 5.0f, (float) sr * 0.45f) / (float) sr); }
    inline float lp (float x) { z = x * (1.0f - a) + z * a; return z; }
    inline float hp (float x) { return x - lp (x); }
    void clear() { z = 0; }
};

struct EnvFollower
{
    float env = 0, att = 0.01f, rel = 0.001f;
    void set (float attackMs, float releaseMs, double sr)
    {
        att = 1.0f - std::exp (-1.0f / (0.001f * attackMs * (float) sr));
        rel = 1.0f - std::exp (-1.0f / (0.001f * releaseMs * (float) sr));
    }
    inline float tick (float x)
    {
        x = std::fabs (x);
        env += (x > env ? att : rel) * (x - env);
        return env;
    }
};

// Tiny deterministic RNG (so IRs and ER patterns are reproducible)
struct Rng
{
    uint32_t s;
    explicit Rng (uint32_t seed = 1) : s (seed ? seed : 1) {}
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float uniform() { return (float) (next() & 0xFFFFFF) / 16777216.0f; }          // [0,1)
    inline float bipolar() { return uniform() * 2.0f - 1.0f; }
    inline float gaussian() { float a = 0; for (int i = 0; i < 4; ++i) a += bipolar(); return a * 0.866f; }
};

// Radix-2 complex FFT
class FFT
{
public:
    explicit FFT (int n = 1024) { init (n); }
    void init (int n)
    {
        N = n; tw.resize ((size_t) n / 2); rev.resize ((size_t) n);
        int bits = 0; while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i)
        {
            int r = 0; for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
        for (int i = 0; i < n / 2; ++i)
            tw[(size_t) i] = std::complex<float> (std::cos (kTwoPi * (float) i / (float) n), -std::sin (kTwoPi * (float) i / (float) n));
    }
    int size() const { return N; }
    void forward (std::complex<float>* x) const { run (x, false); }
    void inverse (std::complex<float>* x) const
    {
        run (x, true);
        const float s = 1.0f / (float) N;
        for (int i = 0; i < N; ++i) x[i] *= s;
    }
private:
    void run (std::complex<float>* x, bool inv) const
    {
        for (int i = 0; i < N; ++i) { int j = rev[(size_t) i]; if (j > i) std::swap (x[i], x[j]); }
        for (int len = 2; len <= N; len <<= 1)
        {
            const int half = len >> 1, step = N / len;
            for (int i = 0; i < N; i += len)
                for (int k = 0; k < half; ++k)
                {
                    std::complex<float> w = tw[(size_t) (k * step)];
                    if (inv) w = std::conj (w);
                    const std::complex<float> a = x[i + k], b = x[i + k + half] * w;
                    x[i + k] = a + b; x[i + k + half] = a - b;
                }
        }
    }
    int N = 0;
    std::vector<std::complex<float>> tw;
    std::vector<int> rev;
};
} // namespace bloom
