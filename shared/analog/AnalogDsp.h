// Shared analog-modelling library: basic building blocks.
// Pure C++17, header-only, no JUCE. Used by Character and Console Strip.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace analog
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain(float db) { return std::pow(10.0f, db * 0.05f); }
inline float gainToDb(float g) { return 20.0f * std::log10(std::max(g, 1.0e-9f)); }
inline float clampf(float v, float lo, float hi) { return std::min(hi, std::max(lo, v)); }
// NaN/inf check that survives -ffast-math
inline bool isFinite(float v) { uint32_t u; std::memcpy(&u, &v, 4); return (u & 0x7f800000u) != 0x7f800000u; }
inline bool isFinite(double v) { uint64_t u; std::memcpy(&u, &v, 8); return (u & 0x7ff0000000000000ull) != 0x7ff0000000000000ull; }
inline float signf(float v) { return v > 0.0f ? 1.0f : (v < 0.0f ? -1.0f : 0.0f); }

// One-pole low-pass in double precision; high-pass is x - lp(x).
struct OnePole
{
    double a = 0.0, z = 0.0;
    void setCutoff(double hz, double fs) { a = std::exp(-2.0 * kPi * std::clamp(hz, 0.1, fs * 0.49) / fs); }
    inline float lp(float x) { z = x + a * (z - x); return (float) z; }
    inline float hp(float x) { return x - lp(x); }
    void reset(float v = 0.0f) { z = v; }
};

// Transposed direct form II biquad, double precision, RBJ cookbook designs.
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, s1 = 0, s2 = 0;
    inline float process(float xin)
    {
        const double x = xin, y = b0 * x + s1;
        s1 = b1 * x - a1 * y + s2;
        s2 = b2 * x - a2 * y;
        return (float) y;
    }
    void reset() { s1 = s2 = 0; }
    void identity() { b0 = 1; b1 = b2 = a1 = a2 = 0; }
    void set(double nb0, double nb1, double nb2, double na0, double na1, double na2)
    {
        b0 = nb0 / na0; b1 = nb1 / na0; b2 = nb2 / na0; a1 = na1 / na0; a2 = na2 / na0;
    }
    static double w0(double hz, double fs) { return 2.0 * kPi * std::clamp(hz, 1.0, fs * 0.49) / fs; }
    void lowpass(double hz, double q, double fs)
    {
        const double w = w0(hz, fs), c = std::cos(w), al = std::sin(w) / (2 * q);
        set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass(double hz, double q, double fs)
    {
        const double w = w0(hz, fs), c = std::cos(w), al = std::sin(w) / (2 * q);
        set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bandpass(double hz, double q, double fs) // 0 dB peak
    {
        const double w = w0(hz, fs), c = std::cos(w), al = std::sin(w) / (2 * q);
        set(al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void peak(double hz, double q, double db, double fs)
    {
        const double A = std::pow(10.0, db / 40.0), w = w0(hz, fs), c = std::cos(w), al = std::sin(w) / (2 * q);
        set(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowShelf(double hz, double q, double db, double fs)
    {
        const double A = std::pow(10.0, db / 40.0), w = w0(hz, fs), c = std::cos(w), al = std::sin(w) / (2 * q);
        const double sq = 2 * std::sqrt(A) * al;
        set(A * ((A + 1) - (A - 1) * c + sq), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sq),
            (A + 1) + (A - 1) * c + sq, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sq);
    }
    void highShelf(double hz, double q, double db, double fs)
    {
        const double A = std::pow(10.0, db / 40.0), w = w0(hz, fs), c = std::cos(w), al = std::sin(w) / (2 * q);
        const double sq = 2 * std::sqrt(A) * al;
        set(A * ((A + 1) + (A - 1) * c + sq), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sq),
            (A + 1) - (A - 1) * c + sq, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sq);
    }
    // magnitude response at hz (for tests and displays)
    double magnitude(double hz, double fs) const
    {
        const double w = 2.0 * kPi * hz / fs;
        const double cr = std::cos(w), ci = -std::sin(w), c2r = std::cos(2 * w), c2i = -std::sin(2 * w);
        const double nr = b0 + b1 * cr + b2 * c2r, ni = b1 * ci + b2 * c2i;
        const double dr = 1 + a1 * cr + a2 * c2r, di = a1 * ci + a2 * c2i;
        return std::sqrt((nr * nr + ni * ni) / (dr * dr + di * di));
    }
};

// Small fast PRNG, uniform in [-1, 1].
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    explicit Rng(uint32_t seed = 0x9E3779B9u) : s(seed ? seed : 1u) {}
    inline float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s & 0xFFFFFF) / 16777215.0f * 2.0f - 1.0f; }
};

// Pink-ish noise (Paul Kellet's economy filter), roughly unit RMS.
struct PinkNoise
{
    Rng rng;
    float b0 = 0, b1 = 0, b2 = 0;
    explicit PinkNoise(uint32_t seed = 12345u) : rng(seed) {}
    inline float next()
    {
        const float w = rng.next();
        b0 = 0.99765f * b0 + w * 0.0990460f;
        b1 = 0.96300f * b1 + w * 0.2965164f;
        b2 = 0.57000f * b2 + w * 1.0526913f;
        return (b0 + b1 + b2 + w * 0.1848f) * 0.55f;
    }
    void reset() { b0 = b1 = b2 = 0; }
};

// Circular delay line with cubic (Hermite) fractional read.
class FracDelay
{
public:
    void setMaxDelay(int samples)
    {
        size_t n = 4;
        while (n < (size_t) samples + 8) n <<= 1;
        buf.assign(n, 0.0f);
        mask = n - 1;
        pos = 0;
    }
    void reset() { std::fill(buf.begin(), buf.end(), 0.0f); pos = 0; }
    inline void push(float x) { pos = (pos + 1) & mask; buf[pos] = x; }
    // delay in samples (>= 1 for the interpolator's look-back); integer delays are exact
    inline float read(double delay) const
    {
        delay = std::clamp(delay, 1.0, (double) (buf.size() - 4));
        const double fi = std::floor(delay);
        const float t = (float) (delay - fi);
        const size_t i = (size_t) fi;
        const float xm1 = at(i - 1), x0 = at(i), x1 = at(i + 1), x2 = at(i + 2);
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }
    inline float readInt(size_t delay) const { return at(delay); }
    size_t capacity() const { return buf.size(); }

private:
    inline float at(size_t d) const { return buf[(pos - d) & mask]; }
    std::vector<float> buf { std::vector<float>(4, 0.0f) };
    size_t mask = 3, pos = 0;
};

// Peak envelope follower with separate attack and release (time constants in ms).
struct Envelope
{
    double att = 0.9, rel = 0.99, env = 0.0;
    void setTimes(double attackMs, double releaseMs, double fs)
    {
        att = std::exp(-1.0 / (std::max(attackMs, 0.001) * 0.001 * fs));
        rel = std::exp(-1.0 / (std::max(releaseMs, 0.001) * 0.001 * fs));
    }
    inline float process(float x)
    {
        const double a = std::abs(x);
        env = a > env ? a + att * (env - a) : a + rel * (env - a);
        return (float) env;
    }
    void reset() { env = 0; }
};
} // namespace analog
