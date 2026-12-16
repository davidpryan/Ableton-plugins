#pragma once
// Small self-contained radix-2 FFT (no JUCE) used by the analyzer, the linear-phase
// convolver, the spectral stage and the kernel designer.
#include <cmath>
#include <complex>
#include <vector>
#include <cstdint>

namespace prism
{
template <typename T>
class FftT
{
public:
    using C = std::complex<T>;
    FftT() = default;
    explicit FftT (int n) { init (n); }

    void init (int n)
    {
        size = n;
        int l = 0;
        while ((1 << l) < n) ++l;
        order = l;
        rev.assign ((size_t) n, 0);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < l; ++b) if (i & (1 << b)) r |= 1 << (l - 1 - b);
            rev[(size_t) i] = r;
        }
        tw.resize ((size_t) n / 2 + 1);
        for (int i = 0; i < n / 2; ++i)
        {
            const double a = -2.0 * 3.14159265358979323846 * i / n;
            tw[(size_t) i] = C ((T) std::cos (a), (T) std::sin (a));
        }
    }

    int getSize() const { return size; }

    // forward: X[k] = sum x[n] e^{-j2pi nk/N}; inverse is unscaled (divide by N yourself).
    void forward (C* x) const { run (x, false); }
    void inverse (C* x) const { run (x, true); }

private:
    void run (C* x, bool inv) const
    {
        for (int i = 0; i < size; ++i)
        {
            const int r = rev[(size_t) i];
            if (r > i) std::swap (x[i], x[r]);
        }
        for (int len = 2; len <= size; len <<= 1)
        {
            const int half = len >> 1, step = size / len;
            for (int i = 0; i < size; i += len)
                for (int k = 0; k < half; ++k)
                {
                    C w = tw[(size_t) (k * step)];
                    if (inv) w = std::conj (w);
                    const C a = x[i + k];
                    const C b = x[i + k + half] * w;
                    x[i + k] = a + b;
                    x[i + k + half] = a - b;
                }
        }
    }
    int size = 0, order = 0;
    std::vector<int> rev;
    std::vector<C> tw;
};

using Fft = FftT<float>;
using FftD = FftT<double>;
} // namespace prism
