// Small DSP building blocks. Pure C++, header only.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace ru
{
constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;

inline float dbToGain(float db) { return std::pow(10.0f, db * 0.05f); }
inline float clampf(float v, float lo, float hi) { return std::min(hi, std::max(lo, v)); }

// Fast deterministic noise, white in [-1, 1].
struct Noise
{
    uint32_t s = 0x9E3779B9u;
    void seed(uint32_t v) { s = v ? v : 0x9E3779B9u; }
    float next()
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        return (float) (int32_t) s * (1.0f / 2147483648.0f);
    }
};

struct OnePoleLP
{
    float a = 1, z = 0;
    void setCutoff(double hz, double fs) { a = (float) (1.0 - std::exp(-kTwoPi * std::min(hz, 0.49 * fs) / fs)); }
    float process(float x) { z += a * (x - z); return z; }
    void reset() { z = 0; }
};

struct DcBlock
{
    float r = 0.995f, x1 = 0, y1 = 0;
    void setup(double fs, double hz = 12.0) { r = (float) std::exp(-kTwoPi * hz / fs); }
    float process(float x) { const float y = x - x1 + r * y1; x1 = x; y1 = y; return y; }
    void reset() { x1 = y1 = 0; }
};

// RBJ biquad, transposed direct form II.
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    float process(float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void reset() { z1 = z2 = 0; }
    void set(double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
        a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
    }
    void lowpass(double f, double q, double fs)
    {
        const double w = kTwoPi * std::min(f, 0.45 * fs) / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        set((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass(double f, double q, double fs)
    {
        const double w = kTwoPi * std::min(f, 0.45 * fs) / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        set((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void bandpass(double f, double q, double fs)
    {
        const double w = kTwoPi * std::min(f, 0.45 * fs) / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        set(al, 0, -al, 1 + al, -2 * c, 1 - al);
    }
    void peak(double f, double q, double db, double fs)
    {
        const double A = std::pow(10.0, db / 40), w = kTwoPi * std::min(f, 0.45 * fs) / fs, c = std::cos(w), al = std::sin(w) / (2 * q);
        set(1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void lowShelf(double f, double db, double fs)
    {
        const double A = std::pow(10.0, db / 40), w = kTwoPi * std::min(f, 0.45 * fs) / fs, c = std::cos(w), s = std::sin(w);
        const double al = s / 2 * std::sqrt(2.0), sa = 2 * std::sqrt(A) * al;
        set(A * ((A + 1) - (A - 1) * c + sa), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sa),
            (A + 1) + (A - 1) * c + sa, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sa);
    }
    void highShelf(double f, double db, double fs)
    {
        const double A = std::pow(10.0, db / 40), w = kTwoPi * std::min(f, 0.45 * fs) / fs, c = std::cos(w), s = std::sin(w);
        const double al = s / 2 * std::sqrt(2.0), sa = 2 * std::sqrt(A) * al;
        set(A * ((A + 1) + (A - 1) * c + sa), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sa),
            (A + 1) - (A - 1) * c + sa, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sa);
    }
};

// tanh soft clipper with first-order antiderivative anti-aliasing.
struct AdaaTanh
{
    float x1 = 0;
    static float F(float x) { const float a = std::abs(x); return a > 15.0f ? a - 0.6931472f : std::log(std::cosh(x)); }
    float process(float x)
    {
        const float d = x - x1;
        float y;
        if (std::abs(d) < 1e-4f) y = std::tanh(0.5f * (x + x1));
        else y = (F(x) - F(x1)) / d;
        x1 = x;
        return y;
    }
    void reset() { x1 = 0; }
};

// Linear ramp toward a target over a block.
struct Smoothed
{
    float cur = 0, target = 0, step = 0; int left = 0;
    void reset(float v) { cur = target = v; left = 0; step = 0; }
    void set(float v, int samples)
    {
        if (std::abs(v - target) < 1e-9f && left == 0) return;
        target = v; left = std::max(1, samples); step = (target - cur) / (float) left;
    }
    float next() { if (left > 0) { cur += step; if (--left == 0) cur = target; } return cur; }
};

// Damped delay line used by the room.
struct DelayLine
{
    std::vector<float> buf; int pos = 0, mask = 0;
    void init(int maxLen)
    {
        int n = 1; while (n < maxLen + 2) n <<= 1;
        buf.assign((size_t) n, 0.0f); mask = n - 1; pos = 0;
    }
    void push(float x) { buf[(size_t) pos] = x; pos = (pos + 1) & mask; }
    float tap(int d) const { return buf[(size_t) ((pos - 1 - d) & mask)]; }
    float tapFrac(float d) const
    {
        const int i = (int) d; const float f = d - (float) i;
        return tap(i) + f * (tap(i + 1) - tap(i));
    }
    void clear() { std::fill(buf.begin(), buf.end(), 0.0f); }
};

// 8-line feedback delay network: a small wooden room around the instrument.
class Room
{
public:
    void prepare(double fs)
    {
        sr = fs;
        const double scale = fs / 48000.0;
        for (int i = 0; i < 8; ++i) lines[(size_t) i].init((int) (kBase[i] * 2.6 * scale) + 8);
        pre.init((int) (0.05 * fs) + 8);
        for (auto& d : damp) d.reset();
        for (auto& d : inDiff) d.init((int) (0.012 * fs) + 4);
        lfoPhase = 0;
        setSize(0.4f);
    }
    void setSize(float s)
    {
        size = clampf(s, 0.0f, 1.0f);
        const double scale = sr / 48000.0 * (0.45 + 2.1 * size);
        for (int i = 0; i < 8; ++i) len[(size_t) i] = (float) (kBase[i] * scale);
        const double t60 = 0.35 + 2.4 * size * size;
        for (int i = 0; i < 8; ++i)
        {
            const double secs = len[(size_t) i] / sr;
            g[(size_t) i] = (float) std::pow(10.0, -3.0 * secs / t60);
        }
        const double dampHz = 9000.0 - 5000.0 * size;
        for (auto& d : damp) d.setCutoff(dampHz, sr);
        preDelay = (float) (0.004 + 0.022 * size) * (float) sr;
    }
    void process(float inL, float inR, float& outL, float& outR)
    {
        pre.push(0.5f * (inL + inR));
        float x = pre.tapFrac(preDelay);
        // two allpass diffusers on the input
        for (int k = 0; k < 2; ++k)
        {
            auto& d = inDiff[(size_t) k];
            const int dl = (int) ((k == 0 ? 0.0047 : 0.0071) * sr);
            const float v = d.tap(dl);
            const float w = x + 0.6f * v;
            d.push(w);
            x = v - 0.6f * w;
        }
        lfoPhase += 0.6 / sr; if (lfoPhase >= 1) lfoPhase -= 1;
        const float mod = (float) std::sin(kTwoPi * lfoPhase) * 6.0f;
        float o[8];
        for (int i = 0; i < 8; ++i)
            o[i] = lines[(size_t) i].tapFrac(std::max(1.0f, len[(size_t) i] + (i & 1 ? mod : -mod)));
        // Householder mix
        float sum = 0; for (float v : o) sum += v;
        sum *= 0.25f;
        for (int i = 0; i < 8; ++i)
        {
            float v = (o[i] - sum) * g[(size_t) i];
            v = damp[(size_t) i].process(v);
            lines[(size_t) i].push(v + x * (i < 4 ? 1.0f : -1.0f) * 0.35f);
        }
        outL = 0.5f * (o[0] - o[2] + o[4] - o[6]) + 0.25f * (o[1] + o[5]);
        outR = 0.5f * (o[1] - o[3] + o[5] - o[7]) + 0.25f * (o[2] + o[6]);
    }
    void clear()
    {
        for (auto& l : lines) l.clear();
        for (auto& d : inDiff) d.clear();
        for (auto& d : damp) d.reset();
        pre.clear();
    }

private:
    static constexpr int kBase[8] = { 601, 683, 757, 829, 907, 977, 1051, 1123 };
    double sr = 48000, lfoPhase = 0;
    float size = 0.4f, preDelay = 0;
    std::array<DelayLine, 8> lines;
    std::array<DelayLine, 2> inDiff;
    DelayLine pre;
    std::array<float, 8> len {}, g {};
    std::array<OnePoleLP, 8> damp;
};

// Four-stage phaser, one LFO, stereo by quadrature.
class Phaser
{
public:
    void prepare(double fs) { sr = fs; reset(); }
    void reset() { for (auto& s : st) s = 0; phase = 0; fbL = fbR = 0; }
    void process(float& l, float& r, float mix, float rateHz)
    {
        phase += rateHz / sr; if (phase >= 1) phase -= 1;
        const double sweepL = 0.5 + 0.5 * std::sin(kTwoPi * phase);
        const double sweepR = 0.5 + 0.5 * std::sin(kTwoPi * phase + 1.3);
        const float aL = coeff(sweepL), aR = coeff(sweepR);
        float xl = l + 0.35f * fbL, xr = r + 0.35f * fbR;
        for (int k = 0; k < 4; ++k)
        {
            xl = allpass(xl, aL, st[(size_t) k]);
            xr = allpass(xr, aR, st[(size_t) (k + 4)]);
        }
        fbL = xl; fbR = xr;
        l = l * (1 - 0.5f * mix) + xl * 0.5f * mix * 1.4f;
        r = r * (1 - 0.5f * mix) + xr * 0.5f * mix * 1.4f;
    }

private:
    float coeff(double sweep) const
    {
        const double f = 180.0 * std::pow(2.0, sweep * 4.6);
        const double t = std::tan(kPi * std::min(f, 0.45 * sr) / sr);
        return (float) ((t - 1) / (t + 1));
    }
    static float allpass(float x, float a, float& z)
    {
        const float y = a * x + z;
        z = x - a * y;
        return y;
    }
    double sr = 48000, phase = 0;
    std::array<float, 8> st {};
    float fbL = 0, fbR = 0;
};
} // namespace ru
