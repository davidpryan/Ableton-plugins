#pragma once
// JUCE-free DSP primitives.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace cmp::dsp
{
inline constexpr double kPi = 3.14159265358979323846;

inline float dbToLin (float db) noexcept { return std::exp (db * 0.11512925464970229f); }
inline float linToDb (float x) noexcept  { return 8.685889638065035f * std::log (std::max (x, 1.0e-9f)); }
inline float clampf (float x, float lo, float hi) noexcept { return x < lo ? lo : (x > hi ? hi : x); }
inline float timeCoef (float ms, double sr) noexcept
{
    const double s = std::max (ms, 0.001f) * 0.001 * sr;
    return (float) std::exp (-1.0 / s);
}

/** RBJ biquad, transposed direct form II with double state. */
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() noexcept { z1 = z2 = 0; }
    void set (double nb0, double nb1, double nb2, double a0, double na1, double na2) noexcept
    {
        b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0;
    }
    static double fix (double f, double sr) noexcept { return std::min (std::max (f, 5.0), sr * 0.49); }
    void lowpass (double f, double sr, double q = 0.70710678) noexcept
    {
        const double w = 2 * kPi * fix (f, sr) / sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass (double f, double sr, double q = 0.70710678) noexcept
    {
        const double w = 2 * kPi * fix (f, sr) / sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void allpass (double f, double sr, double q = 0.70710678) noexcept
    {
        const double w = 2 * kPi * fix (f, sr) / sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        set (1 - al, -2 * c, 1 + al, 1 + al, -2 * c, 1 - al);
    }
    void copyCoefs (const Biquad& o) noexcept { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }
    inline float process (float x) noexcept
    {
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
};

/** Integer delay line (one channel). */
struct Delay
{
    std::vector<float> buf; int mask = 0, w = 0;
    void prepare (int maxSamples)
    {
        int n = 16; while (n < maxSamples + 2) n <<= 1;
        buf.assign ((size_t) n, 0.f); mask = n - 1; w = 0;
    }
    void reset() { std::fill (buf.begin(), buf.end(), 0.f); w = 0; }
    inline void push (float x) noexcept { buf[(size_t) w] = x; w = (w + 1) & mask; }
    /** d = 0 returns the sample just pushed. */
    inline float read (int d) const noexcept { return buf[(size_t) ((w - 1 - d) & mask)]; }
};

/** One-pole high-pass used as a DC blocker. */
struct DcBlock
{
    float x1 = 0, y1 = 0, r = 0.999f;
    void setup (double sr) { r = (float) std::exp (-2.0 * kPi * 8.0 / sr); }
    void reset() { x1 = y1 = 0; }
    inline float process (float x) noexcept { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
};

/** Linkwitz-Riley 4th-order crossover network with up to 8 bands, phase-aligned by all-pass compensation.
    Sum of all bands is an all-pass of the input. Stereo. */
class Crossover
{
public:
    static constexpr int kMaxBands = 8;
    void prepare (double sampleRate) { sr = sampleRate; dirty = true; reset(); }
    void reset() { for (auto& s : st) for (auto& ch : s) for (auto& b : ch) b.reset(); for (auto& a : ap) for (auto& b : a) for (auto& c : b) c.reset(); }
    void setBands (int n, const float* freqs)
    {
        nb = std::max (2, std::min (n, kMaxBands));
        for (int i = 0; i < nb - 1; ++i) if (std::fabs (f[i] - freqs[i]) > 1e-3f) { f[i] = freqs[i]; dirty = true; }
        if (dirty) update();
    }
    int bands() const noexcept { return nb; }
    /** in: [2]; out[band][ch] */
    inline void process (const float* in, float out[kMaxBands][2]) noexcept
    {
        for (int c = 0; c < 2; ++c)
        {
            float rest = in[c];
            for (int k = 0; k < nb - 1; ++k)
            {
                auto& s = st[k][c];       // 0,1 = LP cascade; 2,3 = HP cascade
                const float lo = s[1].process (s[0].process (rest));
                const float hi = s[3].process (s[2].process (rest));
                float band = lo;
                for (int j = k + 1; j < nb - 1; ++j) band = ap[k][j][c].process (band);
                out[k][c] = band;
                rest = hi;
            }
            out[nb - 1][c] = rest;
        }
    }
private:
    void update()
    {
        for (int k = 0; k < nb - 1; ++k)
            for (int c = 0; c < 2; ++c)
            {
                st[k][c][0].lowpass (f[k], sr);  st[k][c][1].copyCoefs (st[k][c][0]);
                st[k][c][2].highpass (f[k], sr); st[k][c][3].copyCoefs (st[k][c][2]);
                for (int b = 0; b < k; ++b) ap[b][k][c].allpass (f[k], sr);   // band b is compensated by crossovers after it
            }
        dirty = false;
    }
    double sr = 48000; int nb = 4; bool dirty = true;
    float f[kMaxBands] {};
    Biquad st[kMaxBands][2][4];
    Biquad ap[kMaxBands][kMaxBands][2];   // [band][crossover][ch]
};

/** Linear-phase-free halfband FIR oversampler (2x/4x/8x). Latency in base samples: 24, 36, 42. */
class Oversampler
{
public:
    static constexpr int N = 49, C = 24;
    static const std::array<float, N>& kernel()
    {
        static const std::array<float, N> k = []
        {
            std::array<float, N> h {};
            auto i0 = [] (double x) { double s = 1, t = 1; for (int i = 1; i < 40; ++i) { t *= (x / (2 * i)) * (x / (2 * i)); s += t; } return s; };
            const double beta = 9.0;
            double sum = 0;
            for (int n = 0; n < N; ++n)
            {
                const double k2 = (n - C) * 0.5;
                const double sinc = (n == C) ? 1.0 : std::sin (kPi * k2) / (kPi * k2);
                const double r = (double) (n - C) / C;
                const double win = i0 (beta * std::sqrt (std::max (0.0, 1 - r * r))) / i0 (beta);
                h[(size_t) n] = (float) (0.5 * sinc * win);
                sum += h[(size_t) n];
            }
            for (auto& v : h) v = (float) (v / sum);   // DC gain 1 for a halfband at decimation 2 => 0.5 centre; renormalise below
            return h;
        }();
        return k;
    }
    static int latencyFor (int factorIndex) noexcept   // 0=off,1=2x,2=4x,3=8x
    {
        static const int l[4] = { 0, 24, 36, 42 };
        return l[std::max (0, std::min (3, factorIndex))];
    }
    void prepare (int maxBlock)
    {
        for (int ch = 0; ch < 2; ++ch)
        {
            for (int s = 0; s < 3; ++s) { upH[ch][s].assign (64, 0.f); dnH[ch][s].assign (128, 0.f); upW[ch][s] = 0; dnW[ch][s] = 0; }
            bufA[ch].assign ((size_t) maxBlock * 8 + 16, 0.f);
            bufB[ch].assign ((size_t) maxBlock * 8 + 16, 0.f);
        }
    }
    void reset()
    {
        for (int ch = 0; ch < 2; ++ch)
            for (int s = 0; s < 3; ++s) { std::fill (upH[ch][s].begin(), upH[ch][s].end(), 0.f); std::fill (dnH[ch][s].begin(), dnH[ch][s].end(), 0.f); }
    }
    /** Process one channel in place: x -> up -> fn(float*, int) at the high rate -> down. */
    template <typename Fn>
    void process (int ch, float* x, int n, int factorIndex, Fn&& fn)
    {
        const int stages = factorIndex;                 // 1,2,3
        float* cur = x; int len = n;
        float* a = bufA[ch].data(); float* b = bufB[ch].data();
        float* dst = a;
        for (int s = 0; s < stages; ++s)
        {
            up (ch, s, cur, len, dst);
            len *= 2; cur = dst; dst = (dst == a) ? b : a;
        }
        fn (cur, len);
        for (int s = stages - 1; s >= 0; --s)
        {
            float* out = (s == 0) ? x : dst;
            down (ch, s, cur, len, out);
            len /= 2; cur = out; dst = (cur == a) ? b : a;
        }
    }
private:
    // The kernel is normalised to unity DC gain as a full-rate lowpass (sum of taps = 1); the upsampler needs gain 2.
    void up (int ch, int s, const float* in, int n, float* out)
    {
        const auto& h = kernel();
        auto& H = upH[ch][s]; int& w = upW[ch][s];
        for (int i = 0; i < n; ++i)
        {
            H[(size_t) (w & 63)] = in[i];
            float odd = 0;
            for (int m = 0; m < 24; ++m) odd += h[(size_t) (2 * m + 1)] * H[(size_t) ((w - m) & 63)];
            out[2 * i]     = 2.f * h[C] * H[(size_t) ((w - 12) & 63)];
            out[2 * i + 1] = 2.f * odd;
            ++w;
        }
    }
    void down (int ch, int s, const float* in, int n, float* out)
    {
        const auto& h = kernel();
        auto& H = dnH[ch][s]; int& w = dnW[ch][s];
        for (int i = 0; i < n / 2; ++i)
        {
            H[(size_t) (w & 127)] = in[2 * i];
            float acc = h[C] * H[(size_t) ((w - C) & 127)];
            for (int m = 0; m < 24; ++m) acc += h[(size_t) (2 * m + 1)] * H[(size_t) ((w - (2 * m + 1)) & 127)];
            ++w;
            H[(size_t) (w & 127)] = in[2 * i + 1];
            ++w;
            out[i] = acc;
        }
    }
    std::vector<float> upH[2][3], dnH[2][3], bufA[2], bufB[2];
    int upW[2][3] {}, dnW[2][3] {};
};
} // namespace cmp::dsp
