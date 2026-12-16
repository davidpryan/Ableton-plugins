#pragma once
// Small, dependency-free DSP helpers shared by the Sample Map engine.
#include <cmath>
#include <complex>
#include <utility>
#include <cstdint>
#include <vector>

namespace sm
{
constexpr double kPi = 3.14159265358979323846;

// Deterministic PRNG (xorshift64*), so seeds give the same sounds on every platform.
struct Rng
{
    uint64_t s;
    explicit Rng(uint64_t seed = 0x9E3779B97F4A7C15ull) : s(seed ? seed : 0x9E3779B97F4A7C15ull) {}
    uint64_t next()
    {
        s ^= s >> 12; s ^= s << 25; s ^= s >> 27;
        return s * 2685821657736338717ull;
    }
    double uniform() { return (double) (next() >> 11) * (1.0 / 9007199254740992.0); } // [0,1)
    double range(double a, double b) { return a + (b - a) * uniform(); }
    double bipolar() { return uniform() * 2.0 - 1.0; }
    double gauss()
    {
        double u1 = uniform(); if (u1 < 1e-12) u1 = 1e-12;
        return std::sqrt(-2.0 * std::log(u1)) * std::cos(2.0 * kPi * uniform());
    }
    int below(int n) { return n <= 0 ? 0 : (int) (uniform() * n) % n; }
};

// In-place radix-2 FFT (size must be a power of two).
inline void fft(std::vector<std::complex<double>>& a)
{
    const size_t n = a.size();
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap(a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * kPi / (double) len;
        const std::complex<double> wl(std::cos(ang), std::sin(ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w(1.0, 0.0);
            for (size_t k = 0; k < len / 2; ++k)
            {
                auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
}

// Topology-preserving-transform state-variable filter (Zavalishin). Stable under modulation.
struct Svf
{
    double ic1 = 0, ic2 = 0, g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0;
    void set(double cutoff, double q, double sr)
    {
        cutoff = std::fmin(std::fmax(cutoff, 10.0), sr * 0.49);
        g = std::tan(kPi * cutoff / sr);
        k = 1.0 / std::fmax(q, 0.05);
        a1 = 1.0 / (1.0 + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0; }
    // Returns low, band, high through references.
    inline void tick(double x, double& lp, double& bp, double& hp)
    {
        const double v3 = x - ic2;
        const double v1 = a1 * ic1 + a2 * v3;
        const double v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2 * v1 - ic1;
        ic2 = 2 * v2 - ic2;
        lp = v2; bp = v1; hp = x - k * v1 - v2;
        if (! std::isfinite(ic1) || ! std::isfinite(ic2)) { ic1 = ic2 = 0; lp = bp = hp = 0; }
    }
    inline double lp(double x) { double l, b, h; tick(x, l, b, h); return l; }
    inline double bp(double x) { double l, b, h; tick(x, l, b, h); return b; }
    inline double hp(double x) { double l, b, h; tick(x, l, b, h); return h; }
};

inline double dbToGain(double db) { return std::pow(10.0, db / 20.0); }
inline double clampd(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }
} // namespace sm
