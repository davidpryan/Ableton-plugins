// Small JUCE-free DSP helpers shared by the Style Coach analysis core.
#pragma once
#include <cmath>
#include <complex>
#include <vector>
#include <atomic>
#include <algorithm>
#include <cstring>
#include <cstdint>

namespace sc
{
constexpr double kPi = 3.14159265358979323846;

inline double dbToGain (double db) noexcept { return std::pow (10.0, db / 20.0); }
inline double powerToDb (double p, double floorDb = -120.0) noexcept
{
    return p > 1.0e-30 ? std::max (floorDb, 10.0 * std::log10 (p)) : floorDb;
}
inline double gainToDb (double g, double floorDb = -120.0) noexcept
{
    return g > 1.0e-30 ? std::max (floorDb, 20.0 * std::log10 (g)) : floorDb;
}

/** Direct-form-I biquad in double precision (the analysis runs offline or on a worker thread). */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0;

    void reset() noexcept { x1 = x2 = y1 = y2 = 0; }

    double process (double x) noexcept
    {
        const double y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y;
        return y;
    }

    void setNormalised (double B0, double B1, double B2, double A0, double A1, double A2) noexcept
    {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }

    // RBJ cookbook designs
    void lowPass (double fs, double f, double q = 0.70710678)
    {
        const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        setNormalised ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highPass (double fs, double f, double q = 0.70710678)
    {
        const double w = 2 * kPi * f / fs, c = std::cos (w), al = std::sin (w) / (2 * q);
        setNormalised ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highShelf (double fs, double f, double gainDb, double q = 0.70710678)
    {
        const double A = std::pow (10.0, gainDb / 40.0), w = 2 * kPi * f / fs;
        const double c = std::cos (w), al = std::sin (w) / (2 * q), sA = 2 * std::sqrt (A) * al;
        setNormalised (A * ((A + 1) + (A - 1) * c + sA), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sA),
                       (A + 1) - (A - 1) * c + sA, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sA);
    }
};

/** In-place iterative radix-2 complex FFT. Size must be a power of two. */
class Fft
{
public:
    void prepare (int n)
    {
        if (n == size) return;
        size = n;
        twiddle.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i)
            twiddle[(size_t) i] = std::polar (1.0, -2.0 * kPi * i / n);
        bitrev.resize ((size_t) n);
        int bits = 0; while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            bitrev[(size_t) i] = r;
        }
    }

    int getSize() const noexcept { return size; }

    void forward (std::complex<double>* d) const noexcept
    {
        for (int i = 0; i < size; ++i)
            if (i < bitrev[(size_t) i]) std::swap (d[i], d[bitrev[(size_t) i]]);
        for (int len = 2; len <= size; len <<= 1)
        {
            const int half = len / 2, step = size / len;
            for (int i = 0; i < size; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const auto t = twiddle[(size_t) (j * step)] * d[i + j + half];
                    d[i + j + half] = d[i + j] - t;
                    d[i + j] += t;
                }
        }
    }

private:
    int size = 0;
    std::vector<std::complex<double>> twiddle;
    std::vector<int> bitrev;
};

/** Single-producer single-consumer ring of interleaved stereo frames.
    The audio thread pushes, the analysis thread pops. Frames that don't fit are dropped (and counted). */
class StereoRing
{
public:
    void prepare (int capacityFrames)
    {
        int c = 1; while (c < capacityFrames) c <<= 1;
        buf.assign ((size_t) c * 2, 0.f);
        mask = c - 1;
        w.store (0); r.store (0);
    }

    int push (const float* L, const float* R, int n) noexcept
    {
        const uint32_t cap = (uint32_t) mask + 1;
        const uint32_t wi = w.load (std::memory_order_relaxed), ri = r.load (std::memory_order_acquire);
        const int freeFrames = (int) (cap - (wi - ri));
        const int m = std::min (n, freeFrames);
        for (int i = 0; i < m; ++i)
        {
            const size_t k = (size_t) ((wi + (uint32_t) i) & (uint32_t) mask) * 2;
            buf[k] = L[i];
            buf[k + 1] = R != nullptr ? R[i] : L[i];
        }
        w.store (wi + (uint32_t) m, std::memory_order_release);
        if (m < n) dropped.fetch_add (n - m, std::memory_order_relaxed);
        return m;
    }

    /** Pops up to maxFrames into separate L/R arrays. Returns frames popped. */
    int pop (float* L, float* R, int maxFrames) noexcept
    {
        const uint32_t ri = r.load (std::memory_order_relaxed), wi = w.load (std::memory_order_acquire);
        const int m = std::min (maxFrames, (int) (wi - ri));
        for (int i = 0; i < m; ++i)
        {
            const size_t k = (size_t) ((ri + (uint32_t) i) & (uint32_t) mask) * 2;
            L[i] = buf[k]; R[i] = buf[k + 1];
        }
        r.store (ri + (uint32_t) m, std::memory_order_release);
        return m;
    }

    std::atomic<int> dropped { 0 };

private:
    std::vector<float> buf;
    int mask = 0;
    std::atomic<uint32_t> w { 0 }, r { 0 };
};
}
