// Transcribe Lab - small JUCE-free DSP helpers: radix-2 FFT, biquad, windows.
#pragma once
#include <cmath>
#include <complex>
#include <vector>

namespace tl
{
constexpr double kPi = 3.14159265358979323846;
using cpx = std::complex<float>;

inline float princarg (float p)
{
    const float twoPi = (float) (2.0 * kPi);
    p = std::fmod (p + (float) kPi, twoPi);
    if (p < 0.f) p += twoPi;
    return p - (float) kPi;
}

// Iterative in-place complex FFT (power-of-two sizes). inverse() is unscaled.
class FFT
{
public:
    explicit FFT (int order = 12) { init (order); }
    void init (int order)
    {
        n = 1 << order;
        rev.assign ((size_t) n, 0);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < order; ++b) if (i & (1 << b)) r |= 1 << (order - 1 - b);
            rev[(size_t) i] = r;
        }
        tw.resize ((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = cpx ((float) std::cos (-2.0 * kPi * i / n), (float) std::sin (-2.0 * kPi * i / n));
    }
    int size() const { return n; }
    void forward (cpx* d) const { run (d, false); }
    void inverse (cpx* d) const { run (d, true); }

private:
    void run (cpx* d, bool inv) const
    {
        for (int i = 0; i < n; ++i) if (i < rev[(size_t) i]) std::swap (d[i], d[rev[(size_t) i]]);
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    cpx w = tw[(size_t) (j * step)];
                    if (inv) w = std::conj (w);
                    const cpx u = d[i + j], v = d[i + j + half] * w;
                    d[i + j] = u + v; d[i + j + half] = u - v;
                }
        }
    }
    int n = 0;
    std::vector<int> rev;
    std::vector<cpx> tw;
};

inline std::vector<float> hann (int n)
{
    std::vector<float> w ((size_t) n);
    for (int i = 0; i < n; ++i) w[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * kPi * i / n));
    return w;
}

// RBJ biquad, transposed direct form II.
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    enum Type { LowPass, HighPass, BandPass, Peak, LowShelf, HighShelf };
    void set (Type t, double sr, double f, double q, double gainDb = 0.0)
    {
        f = std::fmin (f, sr * 0.45);
        const double A = std::pow (10.0, gainDb / 40.0), w = 2.0 * kPi * f / sr, cw = std::cos (w), sw = std::sin (w), al = sw / (2.0 * q);
        double B0 = 1, B1 = 0, B2 = 0, A0 = 1, A1 = 0, A2 = 0;
        switch (t)
        {
            case LowPass:  B0 = (1 - cw) / 2; B1 = 1 - cw; B2 = (1 - cw) / 2; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; break;
            case HighPass: B0 = (1 + cw) / 2; B1 = -(1 + cw); B2 = (1 + cw) / 2; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; break;
            case BandPass: B0 = al; B1 = 0; B2 = -al; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; break;
            case Peak:     B0 = 1 + al * A; B1 = -2 * cw; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * cw; A2 = 1 - al / A; break;
            case LowShelf:
            {
                const double s = 2 * std::sqrt (A) * al;
                B0 = A * ((A + 1) - (A - 1) * cw + s); B1 = 2 * A * ((A - 1) - (A + 1) * cw); B2 = A * ((A + 1) - (A - 1) * cw - s);
                A0 = (A + 1) + (A - 1) * cw + s; A1 = -2 * ((A - 1) + (A + 1) * cw); A2 = (A + 1) + (A - 1) * cw - s; break;
            }
            case HighShelf:
            {
                const double s = 2 * std::sqrt (A) * al;
                B0 = A * ((A + 1) + (A - 1) * cw + s); B1 = -2 * A * ((A - 1) + (A + 1) * cw); B2 = A * ((A + 1) + (A - 1) * cw - s);
                A0 = (A + 1) - (A - 1) * cw + s; A1 = 2 * ((A - 1) - (A + 1) * cw); A2 = (A + 1) - (A - 1) * cw - s; break;
            }
        }
        b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0); a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
    }
    void reset() { z1 = z2 = 0; }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
};
} // namespace tl
