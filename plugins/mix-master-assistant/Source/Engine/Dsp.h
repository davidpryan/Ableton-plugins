// Small DSP building blocks for Mix and Master Assistant. Pure C++, no JUCE, so the engine tests build fast.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <complex>
#include <vector>

namespace mma
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain(float db) { return std::pow(10.0f, db * 0.05f); }
inline float gainToDb(float g) { return 20.0f * std::log10(std::max(g, 1.0e-9f)); }
// NaN/inf check that survives -ffast-math
inline bool isFiniteBits(float v) { uint32_t u; std::memcpy(&u, &v, 4); return (u & 0x7f800000u) != 0x7f800000u; }
inline float clampf(float v, float lo, float hi) { return std::min(hi, std::max(lo, v)); }

// One-pole low-pass; hp(x) = x - lp(x).
struct OnePole
{
    double a = 0.0, z = 0.0;
    void setCutoff(double hz, double fs) { a = std::exp(-2.0 * kPi * std::min(hz, fs * 0.49) / fs); }
    inline float lp(float x) { z = x + a * (z - x); return (float) z; }
    void reset() { z = 0.0; }
};

// Transposed direct form II biquad in double precision (crossovers run down to 40 Hz at 384 kHz).
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double s1 = 0, s2 = 0;

    inline float process(float xin)
    {
        const double x = xin;
        const double y = b0 * x + s1;
        s1 = b1 * x - a1 * y + s2;
        s2 = b2 * x - a2 * y;
        return (float) y;
    }
    void reset() { s1 = s2 = 0; }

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
    void allpass(double hz, double q, double fs)
    {
        const double w = w0(hz, fs), c = std::cos(w), al = std::sin(w) / (2 * q);
        set(1 - al, -2 * c, 1 + al, 1 + al, -2 * c, 1 - al);
    }
    // Constant 0 dB peak gain band-pass.
    void bandpass(double hz, double q, double fs)
    {
        const double w = w0(hz, fs), c = std::cos(w), al = std::sin(w) / (2 * q);
        set(al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void peak(double hz, double q, double db, double fs)
    {
        const double A = std::pow(10.0, db / 40.0), w = w0(hz, fs), c = std::cos(w), al = std::sin(w) / (2 * q);
        set(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
};

// Linear-phase half-band FIR (Kaiser-windowed sinc) for one 2x stage.
inline double besselI0(double x)
{
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 40; ++k)
    {
        term *= (x / (2.0 * k)) * (x / (2.0 * k));
        sum += term;
        if (term < 1e-12 * sum) break;
    }
    return sum;
}

inline std::vector<double> designHalfband(int numTaps, double beta)
{
    std::vector<double> h((size_t) numTaps);
    const double c = (numTaps - 1) * 0.5;
    double sum = 0.0;
    for (int n = 0; n < numTaps; ++n)
    {
        const double t = n - c;
        const double sinc = t == 0.0 ? 0.5 : std::sin(kPi * t * 0.5) / (kPi * t);
        const double r = t / c;
        const double w = besselI0(beta * std::sqrt(std::max(0.0, 1.0 - r * r))) / besselI0(beta);
        h[(size_t) n] = sinc * w;
        sum += h[(size_t) n];
    }
    for (auto& v : h) v /= sum;
    return h;
}

// One 2x up/down stage. Up: 1 sample in -> 2 out. Down: 2 in -> 1 out.
// The round trip has a latency of (numTaps-1)/2 samples at the lower rate (numTaps = 4k+1 or 4k+3).
class HalfbandStage
{
public:
    void init(int numTaps, double beta)
    {
        const auto h = designHalfband(numTaps, beta);
        taps = numTaps;
        center = (numTaps - 1) / 2;
        up0.clear(); up1.clear(); dn.clear();
        // upsampler phases (gain 2): phase 0 uses even k, phase 1 uses odd k
        for (int k = 0; k < numTaps; ++k)
        {
            const double v = 2.0 * h[(size_t) k];
            if (std::abs(v) < 1e-12) continue;
            if ((k & 1) == 0) up0.push_back({ k / 2, v });
            else up1.push_back({ (k - 1) / 2, v });
        }
        for (int k = 0; k < numTaps; ++k)
            if (std::abs(h[(size_t) k]) > 1e-12) dn.push_back({ k, h[(size_t) k] });
        histLen = numTaps / 2 + 2;
        upHist.assign((size_t) histLen * 2, 0.0f);
        dnHist.assign((size_t) taps * 2, 0.0f);
        reset();
    }
    void reset()
    {
        std::fill(upHist.begin(), upHist.end(), 0.0f);
        std::fill(dnHist.begin(), dnHist.end(), 0.0f);
        upPos = 0; dnPos = 0;
    }
    int latencyAtLowRate() const { return center; } // up (center at 2r) + down (center at 2r) = center at r

    inline void up(float x, float& y0, float& y1)
    {
        upPos = (upPos == 0 ? histLen : upPos) - 1;
        upHist[(size_t) upPos] = upHist[(size_t) (upPos + histLen)] = x;
        const float* hp = &upHist[(size_t) upPos]; // hp[i] = x[n-i]
        double a = 0, b = 0;
        for (const auto& t : up0) a += t.c * hp[t.i];
        for (const auto& t : up1) b += t.c * hp[t.i];
        y0 = (float) a; y1 = (float) b;
    }

    inline float down(float x0, float x1)
    {
        push(x0);
        const float* hp = &dnHist[(size_t) dnPos];
        double a = 0;
        for (const auto& t : dn) a += t.c * hp[t.i];
        push(x1);
        return (float) a;
    }

private:
    struct Tap { int i; double c; };
    inline void push(float x)
    {
        dnPos = (dnPos == 0 ? taps : dnPos) - 1;
        dnHist[(size_t) dnPos] = dnHist[(size_t) (dnPos + taps)] = x;
    }
    int taps = 0, center = 0, histLen = 0, upPos = 0, dnPos = 0;
    std::vector<Tap> up0, up1, dn;
    std::vector<float> upHist, dnHist;
};

// 1x/2x/4x/8x oversampler for one channel. Stage tap counts are chosen so the latency is a whole
// number of base-rate samples at every factor: 2x = 23, 4x = 31, 8x = 35.
class Oversampler
{
public:
    static constexpr int kMaxFactorLog2 = 3;
    void init()
    {
        stages[0].init(47, 8.0);
        stages[1].init(33, 7.0);
        stages[2].init(33, 7.0);
    }
    void reset() { for (auto& s : stages) s.reset(); }
    static int latencyFor(int factorLog2)
    {
        static const int lat[4] = { 0, 23, 31, 35 };
        return lat[std::clamp(factorLog2, 0, 3)];
    }

    // in: 1 sample, out: 2^f samples
    inline void up(int f, float x, float* out)
    {
        if (f == 0) { out[0] = x; return; }
        float a, b;
        stages[0].up(x, a, b);
        if (f == 1) { out[0] = a; out[1] = b; return; }
        float t[4];
        stages[1].up(a, t[0], t[1]);
        stages[1].up(b, t[2], t[3]);
        if (f == 2) { for (int i = 0; i < 4; ++i) out[i] = t[i]; return; }
        for (int i = 0; i < 4; ++i) stages[2].up(t[i], out[2 * i], out[2 * i + 1]);
    }
    inline float down(int f, const float* in)
    {
        if (f == 0) return in[0];
        if (f == 1) return stages[0].down(in[0], in[1]);
        float t[4];
        if (f == 3) for (int i = 0; i < 4; ++i) t[i] = stages[2].down(in[2 * i], in[2 * i + 1]);
        else for (int i = 0; i < 4; ++i) t[i] = in[i];
        const float a = stages[1].down(t[0], t[1]);
        const float b = stages[1].down(t[2], t[3]);
        return stages[0].down(a, b);
    }

private:
    std::array<HalfbandStage, 3> stages;
};

// Linkwitz-Riley 4th order section: two cascaded Butterworth biquads.
struct LR4
{
    Biquad a, b;
    void lowpass(double hz, double fs) { a.lowpass(hz, 0.70710678, fs); b.lowpass(hz, 0.70710678, fs); }
    void highpass(double hz, double fs) { a.highpass(hz, 0.70710678, fs); b.highpass(hz, 0.70710678, fs); }
    inline float process(float x) { return b.process(a.process(x)); }
    void reset() { a.reset(); b.reset(); }
};

// Phase-coherent 1-4 band splitter. The bands sum to the input passed through allpasses,
// and dryChain() applies the same allpasses so a dry signal lines up with the band sum.
class Crossover
{
public:
    void setup(int numBands, const float* freqs, double fs)
    {
        nb = numBands;
        if (nb == 2)
        {
            lp[0].lowpass(freqs[0], fs); hp[0].highpass(freqs[0], fs);
            dry[0].allpass(freqs[0], 0.70710678, fs);
        }
        else if (nb == 3)
        {
            lp[0].lowpass(freqs[0], fs); hp[0].highpass(freqs[0], fs);
            lp[1].lowpass(freqs[1], fs); hp[1].highpass(freqs[1], fs);
            comp[0].allpass(freqs[1], 0.70710678, fs);
            dry[0].allpass(freqs[0], 0.70710678, fs);
            dry[1].allpass(freqs[1], 0.70710678, fs);
        }
        else if (nb == 4)
        {
            // first split at f2, then f1 on the low side and f3 on the high side
            lp[0].lowpass(freqs[1], fs); hp[0].highpass(freqs[1], fs);
            lp[1].lowpass(freqs[0], fs); hp[1].highpass(freqs[0], fs);
            lp[2].lowpass(freqs[2], fs); hp[2].highpass(freqs[2], fs);
            comp[0].allpass(freqs[2], 0.70710678, fs); // low branch
            comp[1].allpass(freqs[0], 0.70710678, fs); // high branch
            for (int i = 0; i < 3; ++i) dry[(size_t) i].allpass(freqs[i], 0.70710678, fs);
        }
    }
    void reset()
    {
        for (auto& f : lp) f.reset();
        for (auto& f : hp) f.reset();
        for (auto& f : comp) f.reset();
        for (auto& f : dry) f.reset();
    }
    inline void split(float x, float* out)
    {
        switch (nb)
        {
            case 1: out[0] = x; break;
            case 2: out[0] = lp[0].process(x); out[1] = hp[0].process(x); break;
            case 3:
            {
                out[0] = comp[0].process(lp[0].process(x));
                const float h = hp[0].process(x);
                out[1] = lp[1].process(h); out[2] = hp[1].process(h);
                break;
            }
            default:
            {
                const float l = comp[0].process(lp[0].process(x));
                const float h = comp[1].process(hp[0].process(x));
                out[0] = lp[1].process(l); out[1] = hp[1].process(l);
                out[2] = lp[2].process(h); out[3] = hp[2].process(h);
                break;
            }
        }
    }
    inline float dryChain(float x)
    {
        for (int i = 0; i < nb - 1; ++i) x = dry[(size_t) i].process(x);
        return x;
    }

private:
    int nb = 1;
    std::array<LR4, 3> lp, hp;
    std::array<Biquad, 2> comp;
    std::array<Biquad, 3> dry;
};

// Small fast PRNG
struct Rng
{
    uint32_t s = 0x9E3779B9u;
    inline float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (s & 0xFFFFFF) / 16777215.0f * 2.0f - 1.0f; }
};

// Bilinear transform of an analog biquad (B2 s^2 + B1 s + B0) / (A2 s^2 + A1 s + A0) into b. First-order
// sections pass B2 = A2 = 0. No pre-warping: the tone stack and mic sections sit well below fs/2.
inline void analogToBiquad(Biquad& b, double B2, double B1, double B0, double A2, double A1, double A0, double fs)
{
    const double c = 2.0 * fs, c2 = c * c;
    b.set(B2 * c2 + B1 * c + B0, 2.0 * B0 - 2.0 * B2 * c2, B2 * c2 - B1 * c + B0,
          A2 * c2 + A1 * c + A0, 2.0 * A0 - 2.0 * A2 * c2, A2 * c2 - A1 * c + A0);
}

// RBJ shelves, added to the Biquad helpers above.
inline void lowShelf(Biquad& q, double hz, double db, double fs)
{
    const double A = std::pow(10.0, db / 40.0), w = Biquad::w0(hz, fs), c = std::cos(w), s = std::sin(w);
    const double al = s / 2.0 * std::sqrt(2.0), sa = 2.0 * std::sqrt(A) * al;
    q.set(A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
          (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
}
inline void highShelf(Biquad& q, double hz, double db, double fs)
{
    const double A = std::pow(10.0, db / 40.0), w = Biquad::w0(hz, fs), c = std::cos(w), s = std::sin(w);
    const double al = s / 2.0 * std::sqrt(2.0), sa = 2.0 * std::sqrt(A) * al;
    q.set(A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
          (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
}

// Magnitude of a biquad at hz (used by tests and the cabinet normaliser).
inline double biquadMag(const Biquad& q, double hz, double fs)
{
    const std::complex<double> z = std::polar(1.0, 2.0 * kPi * hz / fs), zi = 1.0 / z;
    const auto num = q.b0 + q.b1 * zi + q.b2 * zi * zi;
    const auto den = 1.0 + q.a1 * zi + q.a2 * zi * zi;
    return std::abs(num / den);
}

// In-place iterative radix-2 complex FFT. inverse = true computes the unscaled inverse.
class Fft
{
public:
    void init(int order)
    {
        n = 1 << order;
        tw.resize((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = std::polar(1.0f, (float) (-2.0 * kPi * i / n));
        rev.resize((size_t) n);
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < order; ++b) if (i & (1 << b)) r |= 1 << (order - 1 - b);
            rev[(size_t) i] = r;
        }
    }
    int size() const { return n; }
    void perform(std::complex<float>* x, bool inverse) const
    {
        for (int i = 0; i < n; ++i)
            if (i < rev[(size_t) i]) std::swap(x[i], x[rev[(size_t) i]]);
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    auto w = tw[(size_t) (j * step)];
                    if (inverse) w = std::conj(w);
                    const auto u = x[i + j], v = x[i + j + half] * w;
                    x[i + j] = u + v;
                    x[i + j + half] = u - v;
                }
        }
    }

private:
    int n = 0;
    std::vector<std::complex<float>> tw;
    std::vector<int> rev;
};

// Fractional-delay read from a power-of-two ring buffer (cubic Hermite).
inline float readHermite(const float* buf, int mask, int writePos, double delay)
{
    const double rp = (double) writePos - delay;
    const int i = (int) std::floor(rp);
    const float f = (float) (rp - i);
    const float xm1 = buf[(i - 1) & mask], x0 = buf[i & mask], x1 = buf[(i + 1) & mask], x2 = buf[(i + 2) & mask];
    const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
    return ((c3 * f + c2) * f + c1) * f + x0;
}

inline int nextPow2(int v) { int p = 1; while (p < v) p <<= 1; return p; }

// Linear parameter smoother that reaches its target in a fixed number of samples.
struct Smoothed
{
    float cur = 0, target = 0, step = 0; int left = 0, len = 1;
    void setLength(int samples) { len = std::max(1, samples); }
    void reset(float v) { cur = target = v; left = 0; step = 0; }
    void set(float v) { if (v != target) { target = v; left = len; step = (target - cur) / (float) len; } }
    inline float next() { if (left > 0) { cur += step; if (--left == 0) cur = target; } return cur; }
};
} // namespace mma
