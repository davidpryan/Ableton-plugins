#include "SpectralWarp.h"
#include <cmath>
#include <algorithm>

namespace tessera::spectral
{

namespace
{
    constexpr float kPi = 3.14159265358979323846f;

    struct FftTables
    {
        std::array<float, kCycle / 2> cosT, sinT;
        std::array<int, kCycle> rev;
        FftTables()
        {
            for (int i = 0; i < kCycle / 2; ++i)
            {
                cosT[(size_t) i] = std::cos (2.0f * kPi * (float) i / (float) kCycle);
                sinT[(size_t) i] = std::sin (2.0f * kPi * (float) i / (float) kCycle);
            }
            int bits = 0;
            while ((1 << bits) < kCycle) ++bits;
            for (int i = 0; i < kCycle; ++i)
            {
                int r = 0;
                for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
                rev[(size_t) i] = r;
            }
        }
    };
    const FftTables& tables() { static const FftTables t; return t; }

    /** In-place complex inverse transform (positive exponent, unnormalised). */
    void inverseFft (float* re, float* im) noexcept
    {
        const auto& t = tables();
        for (int i = 0; i < kCycle; ++i)
        {
            const int j = t.rev[(size_t) i];
            if (j > i) { std::swap (re[i], re[j]); std::swap (im[i], im[j]); }
        }
        for (int len = 2; len <= kCycle; len <<= 1)
        {
            const int half = len / 2, step = kCycle / len;
            for (int i = 0; i < kCycle; i += len)
                for (int k = 0; k < half; ++k)
                {
                    const float wr = t.cosT[(size_t) (k * step)], wi = t.sinT[(size_t) (k * step)];
                    const int a = i + k, b = a + half;
                    const float xr = re[b] * wr - im[b] * wi, xi = re[b] * wi + im[b] * wr;
                    re[b] = re[a] - xr; im[b] = im[a] - xi;
                    re[a] += xr;        im[a] += xi;
                }
        }
    }

    inline float energy (const Spectrum& s) noexcept
    {
        float e = 0.0f;
        for (int k = 1; k <= kHarm; ++k) e += s[(size_t) k].re * s[(size_t) k].re + s[(size_t) k].im * s[(size_t) k].im;
        return e;
    }

    inline float hash01 (int k) noexcept
    {
        unsigned x = (unsigned) k * 2654435761u + 0x9e3779b9u;
        x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; x ^= x >> 16;
        return (float) (x & 0xffffff) / 16777216.0f;
    }
}

void synthesise (const Spectrum& s, int maxHarm, float* out) noexcept
{
    alignas (16) float re[kCycle], im[kCycle];
    std::fill (re, re + kCycle, 0.0f);
    std::fill (im, im + kCycle, 0.0f);
    const int hmax = std::max (0, std::min (maxHarm, kHarm));
    for (int k = 1; k <= hmax; ++k)
    {
        // c_k e^{+i...} at bin k and the conjugate at kCycle - k gives a real signal 2 Re(c_k e^{i...})
        re[k] = s[(size_t) k].re;              im[k] = s[(size_t) k].im;
        re[kCycle - k] = s[(size_t) k].re;     im[kCycle - k] = -s[(size_t) k].im;
    }
    inverseFft (re, im);
    for (int i = 0; i < kCycle; ++i) out[i] = re[i];
    for (int g = 0; g < kGuard; ++g) out[kCycle + g] = out[g];
}

void analyse (const float* sp, Spectrum& out) noexcept
{
    // sp is JUCE's interleaved forward transform of a 2048-sample frame: bin h at [2h], [2h+1], unscaled sum of x e^{-i}
    constexpr float norm = 1.0f / 2048.0f;
    out[0] = {};
    for (int k = 1; k <= kHarm; ++k)
    {
        // forward uses e^{-i}; our synthesis uses e^{+i} with c_k, so c_k = conj-free pairing: c_k = (re + i im) / N
        // sum x e^{-i k n} = S_k  =>  x[n] = (1/N) sum S_k e^{+i k n}, so c_k = S_k / N
        out[(size_t) k].re = sp[2 * k] * norm;
        out[(size_t) k].im = sp[2 * k + 1] * norm;
    }
}

void apply (WarpMode m, float a, Spectrum& s) noexcept
{
    a = std::max (0.0f, std::min (1.0f, a));
    if (a <= 0.0005f || ! isSpectral (m)) return;

    const float before = energy (s);
    if (before < 1.0e-12f) return;
    Spectrum o {};

    switch (m)
    {
        case WarpMode::HarmStretch:
        {
            const float ratio = 1.0f + 3.0f * a;
            for (int k = 1; k <= kHarm; ++k)
            {
                const int k2 = (int) std::lround ((float) k * ratio);
                if (k2 > kHarm) break;
                o[(size_t) k2].re += s[(size_t) k].re; o[(size_t) k2].im += s[(size_t) k].im;
            }
            break;
        }
        case WarpMode::HarmShift:
        {
            const int shift = (int) std::lround (a * 24.0f);
            for (int k = 1; k + shift <= kHarm; ++k) o[(size_t) (k + shift)] = s[(size_t) k];
            break;
        }
        case WarpMode::Smear:
        {
            const int r = std::max (1, (int) std::lround (a * 14.0f));
            const float mix = std::min (1.0f, a * 2.0f);
            for (int k = 1; k <= kHarm; ++k)
            {
                float sum = 0.0f; int cnt = 0;
                for (int j = std::max (1, k - r); j <= std::min (kHarm, k + r); ++j)
                { sum += std::sqrt (s[(size_t) j].re * s[(size_t) j].re + s[(size_t) j].im * s[(size_t) j].im); ++cnt; }
                const float blur = sum / (float) cnt;
                const float mag = std::sqrt (s[(size_t) k].re * s[(size_t) k].re + s[(size_t) k].im * s[(size_t) k].im);
                if (mag < 1.0e-9f)
                {
                    // spread energy into empty bins with a deterministic phase so the smear fills gaps
                    const float ph = 2.0f * kPi * hash01 (k);
                    o[(size_t) k].re = blur * mix * std::cos (ph); o[(size_t) k].im = blur * mix * std::sin (ph);
                }
                else
                {
                    const float g = ((1.0f - mix) * mag + mix * blur) / mag;
                    o[(size_t) k].re = s[(size_t) k].re * g; o[(size_t) k].im = s[(size_t) k].im * g;
                }
            }
            break;
        }
        case WarpMode::TiltDark:
            for (int k = 1; k <= kHarm; ++k) { const float g = std::pow ((float) k, -2.5f * a); o[(size_t) k] = { s[(size_t) k].re * g, s[(size_t) k].im * g }; }
            break;
        case WarpMode::TiltBright:
            for (int k = 1; k <= kHarm; ++k) { const float g = std::pow ((float) k, 1.2f * a); o[(size_t) k] = { s[(size_t) k].re * g, s[(size_t) k].im * g }; }
            break;
        case WarpMode::Comb:
            for (int k = 1; k <= kHarm; ++k)
            {
                const float g = (1.0f - a) + a * std::pow (0.5f + 0.5f * std::cos (2.0f * kPi * (float) k / 5.0f), 2.0f);
                o[(size_t) k] = { s[(size_t) k].re * g, s[(size_t) k].im * g };
            }
            break;
        case WarpMode::OddHarm:
            for (int k = 1; k <= kHarm; ++k) { const float g = (k & 1) ? 1.0f : 1.0f - a; o[(size_t) k] = { s[(size_t) k].re * g, s[(size_t) k].im * g }; }
            break;
        case WarpMode::EvenHarm:
            for (int k = 1; k <= kHarm; ++k) { const float g = (k & 1) ? 1.0f - a : 1.0f; o[(size_t) k] = { s[(size_t) k].re * g, s[(size_t) k].im * g }; }
            break;
        case WarpMode::PhaseScatter:
            for (int k = 2; k <= kHarm; ++k)   // keep the fundamental's phase so pitch and loudness feel stable
            {
                const float rot = a * kPi * (2.0f * hash01 (k) - 1.0f);
                const float c = std::cos (rot), sn = std::sin (rot);
                o[(size_t) k] = { s[(size_t) k].re * c - s[(size_t) k].im * sn, s[(size_t) k].re * sn + s[(size_t) k].im * c };
            }
            o[1] = s[1];
            break;
        case WarpMode::SpecFold:
        {
            const float inv = 1.0f - a;
            const int kc = std::max (2, (int) std::lround (inv * inv * (float) kHarm));
            for (int k = 1; k <= kHarm; ++k)
            {
                int k2 = k;
                if (k > kc) k2 = 2 * kc - k;
                if (k2 < 1) continue;
                o[(size_t) k2].re += s[(size_t) k].re; o[(size_t) k2].im += s[(size_t) k].im;
            }
            break;
        }
        default: return;
    }

    const float after = energy (o);
    if (after < 1.0e-12f) { s = {}; return; }
    const float g = std::min (3.0f, std::sqrt (before / after));
    for (int k = 1; k <= kHarm; ++k) { o[(size_t) k].re *= g; o[(size_t) k].im *= g; }
    s = o;
}

} // namespace tessera::spectral
