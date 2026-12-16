#pragma once
// Small DSP building blocks for Granular Mist. No JUCE dependency.
#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace mist
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float dbToGain (float db) { return std::pow (10.0f, db * 0.05f); }
inline float clampf (float x, float lo, float hi) { return std::min (hi, std::max (lo, x)); }
inline float flushDenorm (float x) { return std::abs (x) < 1.0e-15f ? 0.0f : x; }

/** Fast, deterministic xorshift RNG (audio-thread safe). */
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    explicit Rng (uint32_t seed = 0x9E3779B9u) : s (seed ? seed : 1u) {}
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float uni() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }        // [0,1)
    float bi()  { return uni() * 2.0f - 1.0f; }                                   // [-1,1)
};

/** Linear smoother towards a target over a fixed time. */
struct Smoother
{
    float cur = 0, tgt = 0, step = 0; int left = 0, len = 1;
    void setLength (double sr, double seconds) { len = std::max (1, (int) (sr * seconds)); }
    void reset (float v) { cur = tgt = v; left = 0; step = 0; }
    void set (float v) { if (std::abs (v - tgt) > 1.0e-9f) { tgt = v; left = len; step = (tgt - cur) / (float) len; } }
    float next() { if (left > 0) { cur += step; if (--left == 0) cur = tgt; } return cur; }
    bool moving() const { return left > 0; }
};

/** One-pole lowpass used for envelopes and parameter smoothing. */
struct OnePole
{
    float a = 0, z = 0;
    void setTime (double sr, double seconds) { a = seconds <= 0 ? 0.0f : (float) std::exp (-1.0 / (sr * seconds)); }
    void setCutoff (double sr, double hz) { a = (float) std::exp (-2.0 * 3.14159265358979 * std::min (hz, sr * 0.49) / sr); }
    float process (float x) { z = x + a * (z - x); return z; }
    void reset (float v = 0) { z = v; }
};

/** TPT state-variable filter (Zavalishin). Outputs LP / BP / HP. */
struct Svf
{
    float g = 0, k = 1.4f, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    void set (double sr, double hz, float q /*0.5..20*/)
    {
        hz = std::min (std::max (hz, 10.0), sr * 0.49);
        g = (float) std::tan (3.14159265358979 * hz / sr);
        k = 1.0f / std::max (0.3f, q);
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    void reset() { ic1 = ic2 = 0; }
    inline void tick (float x, float& lp, float& bp, float& hp)
    {
        float v3 = x - ic2;
        float v1 = a1 * ic1 + a2 * v3;
        float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1; ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = x - k * v1 - v2;
    }
    inline float lp (float x) { float l, b, h; tick (x, l, b, h); return l; }
    inline float hp (float x) { float l, b, h; tick (x, l, b, h); return h; }
};

/** Power-of-two circular buffer with fractional (cubic) reads. */
struct Ring
{
    std::vector<float> buf; int mask = 0, w = 0;
    void allocate (int minSize)
    {
        int n = 1; while (n < minSize) n <<= 1;
        buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    int size() const { return mask + 1; }
    inline void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    inline float at (int i) const { return buf[(size_t) (i & mask)]; }
    /** Read at an absolute (wrapped) fractional index, 4-point Hermite. */
    inline float readAbs (double idx) const
    {
        double fl = std::floor (idx); int i = (int) (int64_t) fl; float f = (float) (idx - fl);
        float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
    /** Read `delay` samples behind the write head (delay >= 1). */
    inline float readDelay (double delay) const { return readAbs ((double) w - delay); }
};

/** Iterative radix-2 complex FFT with precomputed twiddles. */
struct Fft
{
    int n = 0, logN = 0; std::vector<std::complex<float>> tw; std::vector<int> rev;
    void init (int size)
    {
        n = size; logN = 0; while ((1 << logN) < n) ++logN;
        tw.resize ((size_t) n / 2); rev.resize ((size_t) n);
        for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = std::polar (1.0f, -kTwoPi * (float) i / (float) n);
        for (int i = 0; i < n; ++i) { int r = 0; for (int b = 0; b < logN; ++b) if (i & (1 << b)) r |= 1 << (logN - 1 - b); rev[(size_t) i] = r; }
    }
    void transform (std::complex<float>* d, bool inverse) const
    {
        for (int i = 0; i < n; ++i) if (i < rev[(size_t) i]) std::swap (d[i], d[rev[(size_t) i]]);
        for (int len = 2; len <= n; len <<= 1)
        {
            int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    auto w = tw[(size_t) (j * step)]; if (inverse) w = std::conj (w);
                    auto u = d[i + j], v = d[i + j + half] * w;
                    d[i + j] = u + v; d[i + j + half] = u - v;
                }
        }
        if (inverse) { float s = 1.0f / (float) n; for (int i = 0; i < n; ++i) d[i] *= s; }
    }
};

/** 8-line feedback delay network reverb with modulated delays and damping. */
struct FdnReverb
{
    static constexpr int N = 8;
    Ring line[N]; OnePole damp[N]; double sr = 48000;
    float baseLen[N] {}, g[N] {}, phase[N] {}, phaseInc[N] {}; float curSize = -1, curDecay = -1;
    Svf inHp;
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        static const float primes[N] = { 1031, 1327, 1523, 1801, 2053, 2311, 2633, 2887 };
        for (int i = 0; i < N; ++i)
        {
            line[i].allocate ((int) (sr * 0.25) + 64);
            baseLen[i] = primes[i] / 44100.0f * (float) sr;
            phase[i] = (float) i * 0.7f; phaseInc[i] = kTwoPi * (0.11f + 0.037f * (float) i) / (float) sr;
            damp[i].setCutoff (sr, 7000.0);
        }
        inHp.set (sr, 120.0, 0.7f);
        curSize = curDecay = -1;
    }
    void reset() { for (auto& l : line) l.clear(); for (auto& d : damp) d.reset(); inHp.reset(); }
    void setParams (float size01, float decaySec)
    {
        if (std::abs (size01 - curSize) < 1e-4f && std::abs (decaySec - curDecay) < 1e-3f) return;
        curSize = size01; curDecay = decaySec;
        float scale = 0.35f + 1.15f * size01;
        for (int i = 0; i < N; ++i)
        {
            float lenSec = baseLen[i] * scale / (float) sr;
            g[i] = std::pow (10.0f, -3.0f * lenSec / std::max (0.1f, decaySec));
        }
    }
    void process (float inL, float inR, float& outL, float& outR)
    {
        float scale = 0.35f + 1.15f * curSize;
        float o[N];
        for (int i = 0; i < N; ++i)
        {
            phase[i] += phaseInc[i]; if (phase[i] > kTwoPi) phase[i] -= kTwoPi;
            float d = baseLen[i] * scale + 12.0f * std::sin (phase[i]) + 16.0f;
            o[i] = damp[i].process (line[i].readDelay (d)) * g[i];
        }
        // Householder mix
        float sum = 0; for (int i = 0; i < N; ++i) sum += o[i];
        sum *= 2.0f / (float) N;
        float in = inHp.hp (0.5f * (inL + inR));
        float side = 0.5f * (inL - inR);
        for (int i = 0; i < N; ++i)
        {
            float x = o[i] - sum + ((i & 1) ? in - side : in + side) * 0.5f;
            line[i].push (flushDenorm (x));
        }
        outL = (o[0] + o[2] + o[4] + o[6]) * 0.6f;
        outR = (o[1] + o[3] + o[5] + o[7]) * 0.6f;
    }
};
} // namespace mist
