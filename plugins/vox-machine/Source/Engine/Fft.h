// Shared with Ghost Voice (plugins/ghost-voice/Source/dsp), namespace renamed to vm::dsp.
#pragma once
// Small iterative radix-2 complex FFT, allocation-free after init().
#include <cmath>
#include <complex>
#include <vector>

namespace vm::dsp
{
class Fft
{
public:
    void init (int order)
    {
        n = 1 << order;
        twiddle.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i)
        {
            double a = -2.0 * 3.14159265358979323846 * i / n;
            twiddle[(size_t) i] = { (float) std::cos (a), (float) std::sin (a) };
        }
        rev.resize ((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < order; ++b)
                if (i & (1 << b)) r |= 1 << (order - 1 - b);
            rev[(size_t) i] = r;
        }
    }
    int size() const { return n; }

    // In-place. inverse = true computes the unscaled inverse transform.
    void perform (std::complex<float>* x, bool inverse) const
    {
        for (int i = 0; i < n; ++i)
            if (i < rev[(size_t) i]) std::swap (x[i], x[rev[(size_t) i]]);

        for (int len = 2; len <= n; len <<= 1)
        {
            int half = len >> 1, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    auto w = twiddle[(size_t) (j * step)];
                    if (inverse) w = std::conj (w);
                    auto u = x[i + j];
                    auto v = x[i + j + half] * w;
                    x[i + j] = u + v;
                    x[i + j + half] = u - v;
                }
        }
    }

private:
    int n = 0;
    std::vector<std::complex<float>> twiddle;
    std::vector<int> rev;
};
} // namespace vm::dsp
