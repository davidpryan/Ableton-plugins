// Small DSP building blocks used by the engine. Pure C++ (no JUCE) so the tests can build them.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace sa
{
constexpr double kPi = 3.14159265358979323846;

inline float dbToGain(float db) { return std::pow(10.0f, db * 0.05f); }
inline float gainToDb(float g) { return 20.0f * std::log10(std::max(g, 1.0e-9f)); }
inline float clampf(float v, float lo, float hi) { return std::min(hi, std::max(lo, v)); }

// ---------------------------------------------------------------- biquad (RBJ designs, transposed DF2)
struct Biquad
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }
    inline float process(float xf)
    {
        const double x = xf;
        const double y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return (float) y;
    }
    void setNormalised(double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
    void lowpass(double fs, double f, double q)
    {
        const double w = 2 * kPi * std::min(f, fs * 0.49) / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        setNormalised((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass(double fs, double f, double q)
    {
        const double w = 2 * kPi * std::min(f, fs * 0.49) / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        setNormalised((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bandpass(double fs, double f, double q) // 0 dB peak
    {
        const double w = 2 * kPi * std::min(f, fs * 0.49) / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        setNormalised(al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void peak(double fs, double f, double q, double db)
    {
        const double A = std::pow(10.0, db / 40.0);
        const double w = 2 * kPi * std::min(f, fs * 0.49) / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        setNormalised(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowShelf(double fs, double f, double db, double s = 1.0)
    {
        const double A = std::pow(10.0, db / 40.0);
        const double w = 2 * kPi * std::min(f, fs * 0.49) / fs, c = std::cos(w), sn = std::sin(w);
        const double al = sn / 2 * std::sqrt((A + 1 / A) * (1 / s - 1) + 2), sa2 = 2 * std::sqrt(A) * al;
        setNormalised(A * ((A + 1) - (A - 1) * c + sa2), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa2),
                      (A + 1) + (A - 1) * c + sa2, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa2);
    }
    void highShelf(double fs, double f, double db, double s = 1.0)
    {
        const double A = std::pow(10.0, db / 40.0);
        const double w = 2 * kPi * std::min(f, fs * 0.49) / fs, c = std::cos(w), sn = std::sin(w);
        const double al = sn / 2 * std::sqrt((A + 1 / A) * (1 / s - 1) + 2), sa2 = 2 * std::sqrt(A) * al;
        setNormalised(A * ((A + 1) + (A - 1) * c + sa2), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa2),
                      (A + 1) - (A - 1) * c + sa2, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa2);
    }
    // magnitude response at frequency f
    double magnitude(double fs, double f) const
    {
        const std::complex<double> z = std::polar(1.0, -2 * kPi * f / fs);
        const auto num = b0 + b1 * z + b2 * z * z;
        const auto den = 1.0 + a1 * z + a2 * z * z;
        return std::abs(num / den);
    }
};

// ---------------------------------------------------------------- first-order filters (bilinear)
struct OnePole
{
    float b0 = 1, b1 = 0, a1 = 0, z = 0;
    void reset() { z = 0; }
    void lowpass(double fs, double f)
    {
        const double k = std::tan(kPi * std::min(f, fs * 0.49) / fs);
        b0 = b1 = (float) (k / (1 + k));
        a1 = (float) ((k - 1) / (k + 1));
    }
    void highpass(double fs, double f)
    {
        const double k = std::tan(kPi * std::min(f, fs * 0.49) / fs);
        b0 = (float) (1 / (1 + k));
        b1 = -b0;
        a1 = (float) ((k - 1) / (k + 1));
    }
    inline float process(float x)
    {
        const float y = b0 * x + z;
        z = b1 * x - a1 * y;
        return y;
    }
};

// smoothing for control values
struct Smoother
{
    double cur = 0, coef = 0.999;
    float target = 0;
    void setTime(double fs, double seconds) { coef = std::exp(-1.0 / std::max(1.0, seconds * fs)); }
    void snap(float v) { cur = target = v; }
    inline float next() { cur = target + coef * (cur - target); return (float) cur; }
};

// ---------------------------------------------------------------- 2x half-band FIR resampling stage
class HalfbandStage
{
public:
    void design(int taps) // taps must be 4k+3
    {
        n = taps;
        h.assign((size_t) n, 0.0f);
        const int mid = n / 2;
        const double beta = 8.0; // Kaiser window, ~ -80 dB stopband
        auto bessel0 = [](double x)
        {
            double s = 1, t = 1;
            for (int k = 1; k < 30; ++k) { t *= (x / (2 * k)) * (x / (2 * k)); s += t; }
            return s;
        };
        const double i0b = bessel0(beta);
        double sum = 0;
        for (int i = 0; i < n; ++i)
        {
            const int m = i - mid;
            const double sinc = m == 0 ? 0.5 : std::sin(kPi * m * 0.5) / (kPi * m);
            const double r = (double) m / mid;
            const double w = bessel0(beta * std::sqrt(std::max(0.0, 1 - r * r))) / i0b;
            h[(size_t) i] = (float) (sinc * w);
            sum += h[(size_t) i];
        }
        for (auto& c : h) c = (float) (c / sum);
        bufUp.assign((size_t) (2 * n), 0.0f);
        bufDown.assign((size_t) (2 * n), 0.0f);
        posUp = posDown = 0;
    }
    void reset()
    {
        std::fill(bufUp.begin(), bufUp.end(), 0.0f);
        std::fill(bufDown.begin(), bufDown.end(), 0.0f);
        posUp = posDown = 0;
    }
    // group delay in samples at the higher rate, for one pass (up or down)
    int delayHigh() const { return n / 2; }

    // one input sample -> two output samples (gain-compensated)
    inline void up(float x, float& o0, float& o1)
    {
        o0 = fir(bufUp, posUp, 2.0f * x);
        o1 = fir(bufUp, posUp, 0.0f);
    }
    // two input samples -> one output sample
    inline float down(float x0, float x1)
    {
        fir(bufDown, posDown, x0);
        return fir(bufDown, posDown, x1);
    }

private:
    inline float fir(std::vector<float>& buf, int& pos, float x)
    {
        // double-length ring buffer so the taps read contiguously
        buf[(size_t) pos] = buf[(size_t) (pos + n)] = x;
        const float* p = buf.data() + pos + 1; // oldest
        float acc = 0;
        for (int i = 0; i < n; ++i) acc += h[(size_t) (n - 1 - i)] * p[i];
        pos = (pos + 1) % n;
        return acc;
    }
    int n = 0;
    std::vector<float> h, bufUp, bufDown;
    int posUp = 0, posDown = 0;
};

// fixed 4x oversampler for a mono signal
class Oversampler4x
{
public:
    void prepare()
    {
        s1.design(47);
        s2.design(19);
    }
    void reset() { s1.reset(); s2.reset(); }
    // latency at the base rate, rounded to whole samples
    int latency() const { return (int) std::lround((s1.delayHigh() * 2) / 2.0 + (s2.delayHigh() * 2) / 4.0); }
    inline void up(float x, float* out4)
    {
        float a, b;
        s1.up(x, a, b);
        s2.up(a, out4[0], out4[1]);
        s2.up(b, out4[2], out4[3]);
    }
    inline float down(const float* in4)
    {
        const float a = s2.down(in4[0], in4[1]);
        const float b = s2.down(in4[2], in4[3]);
        return s1.down(a, b);
    }

private:
    HalfbandStage s1, s2;
};

// ---------------------------------------------------------------- radix-2 complex FFT
class FFT
{
public:
    void init(int size)
    {
        n = size;
        tw.resize((size_t) n / 2);
        for (int i = 0; i < n / 2; ++i) tw[(size_t) i] = std::polar(1.0f, (float) (-2 * kPi * i / n));
        rev.resize((size_t) n);
        int bits = 0;
        while ((1 << bits) < n) ++bits;
        for (int i = 0; i < n; ++i)
        {
            int r = 0;
            for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
            rev[(size_t) i] = r;
        }
    }
    int size() const { return n; }
    void forward(std::complex<float>* d) const { run(d, false); }
    void inverse(std::complex<float>* d) const // includes 1/n
    {
        run(d, true);
        const float s = 1.0f / (float) n;
        for (int i = 0; i < n; ++i) d[i] *= s;
    }

private:
    void run(std::complex<float>* d, bool inv) const
    {
        for (int i = 0; i < n; ++i)
            if (i < rev[(size_t) i]) std::swap(d[i], d[rev[(size_t) i]]);
        for (int len = 2; len <= n; len <<= 1)
        {
            const int half = len / 2, step = n / len;
            for (int i = 0; i < n; i += len)
                for (int j = 0; j < half; ++j)
                {
                    auto w = tw[(size_t) (j * step)];
                    if (inv) w = std::conj(w);
                    const auto t = w * d[i + j + half];
                    d[i + j + half] = d[i + j] - t;
                    d[i + j] += t;
                }
        }
    }
    int n = 0;
    std::vector<std::complex<float>> tw;
    std::vector<int> rev;
};

// ---------------------------------------------------------------- uniformly partitioned convolution (mono)
// Latency is kBlock samples. load() must not run at the same time as process() on the same object.
class PartitionedConvolver
{
public:
    static constexpr int kBlock = 64;
    static constexpr int kFft = 2 * kBlock;
    static constexpr int kBins = kFft / 2 + 1;

    PartitionedConvolver() { fft.init(kFft); }

    void reserve(int maxIrLength)
    {
        const int parts = std::max(1, (maxIrLength + kBlock - 1) / kBlock);
        irSpec.reserve((size_t) parts * kBins);
        fdl.reserve((size_t) parts * kBins);
    }

    void load(const std::vector<float>& ir)
    {
        numParts = std::max(1, (int) ((ir.size() + kBlock - 1) / kBlock));
        irSpec.assign((size_t) numParts * kBins, {});
        fdl.assign((size_t) numParts * kBins, {});
        std::vector<std::complex<float>> tmp((size_t) kFft);
        for (int p = 0; p < numParts; ++p)
        {
            std::fill(tmp.begin(), tmp.end(), std::complex<float>());
            for (int i = 0; i < kBlock; ++i)
            {
                const size_t k = (size_t) (p * kBlock + i);
                if (k < ir.size()) tmp[(size_t) i] = ir[k];
            }
            fft.forward(tmp.data());
            for (int b = 0; b < kBins; ++b) irSpec[(size_t) (p * kBins + b)] = tmp[(size_t) b];
        }
        reset();
    }

    void reset()
    {
        std::fill(fdl.begin(), fdl.end(), std::complex<float>());
        std::fill(std::begin(inBuf), std::end(inBuf), 0.0f);
        std::fill(std::begin(outBuf), std::end(outBuf), 0.0f);
        fill = 0;
        fdlPos = 0;
    }

    inline float process(float x)
    {
        inBuf[kBlock + fill] = x;
        const float y = outBuf[fill];
        if (++fill == kBlock)
        {
            fill = 0;
            runBlock();
        }
        return y;
    }

    bool isLoaded() const { return !irSpec.empty(); }

private:
    void runBlock()
    {
        // overlap-save: transform [previous block | current block]
        for (int i = 0; i < kFft; ++i) work[i] = inBuf[i];
        fft.forward(work);
        fdlPos = (fdlPos + numParts - 1) % numParts;
        std::complex<float>* slot = fdl.data() + (size_t) fdlPos * kBins;
        for (int b = 0; b < kBins; ++b) slot[b] = work[b];

        std::fill(std::begin(acc), std::end(acc), std::complex<float>());
        for (int p = 0; p < numParts; ++p)
        {
            const std::complex<float>* x = fdl.data() + (size_t) ((fdlPos + p) % numParts) * kBins;
            const std::complex<float>* h = irSpec.data() + (size_t) p * kBins;
            for (int b = 0; b < kBins; ++b) acc[b] += x[b] * h[b];
        }
        for (int b = 0; b < kBins; ++b) work[b] = acc[b];
        for (int b = kBins; b < kFft; ++b) work[b] = std::conj(acc[kFft - b]);
        fft.inverse(work);
        for (int i = 0; i < kBlock; ++i) outBuf[i] = work[kBlock + i].real();
        for (int i = 0; i < kBlock; ++i) inBuf[i] = inBuf[kBlock + i];
    }

    FFT fft;
    int numParts = 1;
    std::vector<std::complex<float>> irSpec, fdl;
    std::complex<float> work[kFft] {}, acc[kBins] {};
    float inBuf[kFft] {}, outBuf[kBlock] {};
    int fill = 0, fdlPos = 0;
};

// ---------------------------------------------------------------- delay line with fractional read
class DelayLine
{
public:
    void prepare(int maxSamples)
    {
        int size = 1;
        while (size < maxSamples + 4) size <<= 1;
        buf.assign((size_t) size, 0.0f);
        mask = size - 1;
        w = 0;
    }
    void reset() { std::fill(buf.begin(), buf.end(), 0.0f); w = 0; }
    inline void push(float x) { buf[(size_t) w] = x; w = (w + 1) & mask; }
    // delay in samples (>= 1), read after push
    inline float read(float d) const
    {
        const float rp = (float) w - 1.0f - d;
        int i = (int) std::floor(rp);
        const float f = rp - (float) i;
        const float y0 = buf[(size_t) ((i - 1) & mask)], y1 = buf[(size_t) (i & mask)], y2 = buf[(size_t) ((i + 1) & mask)], y3 = buf[(size_t) ((i + 2) & mask)];
        // 4-point Hermite
        const float c1 = 0.5f * (y2 - y0);
        const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
        const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }
    inline float readInt(int d) const { return buf[(size_t) ((w - 1 - d) & mask)]; }
    int capacity() const { return mask - 3; }

private:
    std::vector<float> buf;
    int mask = 0, w = 0;
};

inline float softClip(float x) { return x / (1.0f + std::abs(x)); }
inline float fastTanh(float x)
{
    x = clampf(x, -5.0f, 5.0f);
    const float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

// fast deterministic noise for modulation
struct Rng
{
    uint32_t s = 0x12345678u;
    inline float next() // -1..1
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (float) ((double) s / 2147483648.0 - 1.0);
    }
};
} // namespace sa
