#pragma once
// JUCE-free DSP for the slowed-and-reverb / witch-house fog modes.
#include "Drift.h"
#include <array>
#include <cmath>
#include <vector>

namespace uw
{
// Real-time varispeed: two crossfaded read heads whose delay grows by (1 - speed) samples per
// sample, so the pitch drops by the speed ratio. Heads wrap every `win` samples under a
// sin^2 window (the classic delay-line pitch shifter). speed 1 = bypass-equivalent.
struct Varispeed
{
    void prepare (double sr)
    {
        win = (float) (0.09 * sr);
        line.prepare ((int) win + 16);
        d1 = 0.f;
    }
    void reset() { line.reset(); d1 = 0.f; }
    float process (float x, float speed)
    {
        speed = std::fmin (1.f, std::fmax (0.25f, speed));
        line.push (x);
        d1 += 1.f - speed;
        if (d1 >= win) d1 -= win;
        float d2 = d1 + 0.5f * win; if (d2 >= win) d2 -= win;
        const float pi = 3.14159265f;
        const float s1 = std::sin (pi * d1 / win), s2 = std::sin (pi * d2 / win);
        return line.read (d1 + 2.f) * s1 * s1 + line.read (d2 + 2.f) * s2 * s2;
    }
private:
    DelayLine line; float win = 4096.f, d1 = 0.f;
};

struct Allpass
{
    void prepare (int n) { line.prepare (n + 2); len = n; }
    void reset() { line.reset(); }
    float process (float x, float g)
    {
        const float d = line.read ((float) len);
        const float v = x + g * d;
        line.push (v);
        return d - g * v;
    }
private:
    DelayLine line; int len = 1;
};

// 8-line feedback delay network, Hadamard mixing, per-line damping, slowly modulated lengths.
struct FdnReverb
{
    static constexpr int N = 8;
    void prepare (double rate)
    {
        sr = rate;
        static const float base[N] = { 1051, 1303, 1627, 1913, 2237, 2539, 2851, 3169 }; // samples @ 44.1k
        const float k = (float) (rate / 44100.0) * 1.f;
        for (int i = 0; i < N; ++i)
        {
            baseLen[i] = base[i] * k;
            line[i].prepare ((int) (baseLen[i] * 2.2f) + 64);
            damp[i] = 0.f; phase[i] = (float) i / (float) N; lfoRate[i] = 0.05f + 0.013f * (float) i;
        }
        pre.prepare ((int) (0.25 * rate) + 8);
        static const int ap[4] = { 142, 107, 379, 277 };
        for (int i = 0; i < 4; ++i) ap_[i].prepare ((int) (ap[i] * k));
        reset();
    }
    void reset()
    {
        for (auto& l : line) l.reset();
        for (auto& a : ap_) a.reset();
        pre.reset();
        for (auto& d : damp) d = 0.f;
        fb.fill (0.f);
    }
    // size 0..1 scales the line lengths; rt60 in seconds; dampHz is the in-loop lowpass.
    void setParams (float size, float rt60Sec, float dampHz, float preDelaySec)
    {
        lenScale = 0.6f + 0.9f * size;
        rt60 = std::fmax (0.2f, rt60Sec);
        dampA = 1.f - std::exp (-6.2831853f * dampHz / (float) sr);
        preSamples = preDelaySec * (float) sr;
    }
    void process (float inL, float inR, float& outL, float& outR)
    {
        pre.push (0.5f * (inL + inR));
        const float pdl = pre.read (std::fmax (1.f, preSamples));
        float xl = ap_[0].process (inL * 0.4f + pdl * 0.6f, 0.6f); xl = ap_[1].process (xl, 0.6f);
        float xr = ap_[2].process (inR * 0.4f + pdl * 0.6f, 0.6f); xr = ap_[3].process (xr, 0.6f);

        float rd[N];
        for (int i = 0; i < N; ++i)
        {
            phase[i] += lfoRate[i] / (float) sr; if (phase[i] >= 1.f) phase[i] -= 1.f;
            const float len = baseLen[i] * lenScale * (1.f + 0.0018f * std::sin (6.2831853f * phase[i]));
            float v = line[i].read (len);
            damp[i] += dampA * (v - damp[i]);
            const float g = std::pow (10.f, -3.f * len / ((float) sr * rt60));   // per-trip gain for rt60
            rd[i] = damp[i] * g;
        }
        // Hadamard (fast Walsh), scaled to be energy preserving
        float a[N];
        for (int i = 0; i < N; i += 2) { a[i] = rd[i] + rd[i + 1]; a[i + 1] = rd[i] - rd[i + 1]; }
        float b[N];
        for (int i = 0; i < N; i += 4) { b[i] = a[i] + a[i + 2]; b[i + 1] = a[i + 1] + a[i + 3]; b[i + 2] = a[i] - a[i + 2]; b[i + 3] = a[i + 1] - a[i + 3]; }
        float c[N];
        for (int i = 0; i < 4; ++i) { c[i] = b[i] + b[i + 4]; c[i + 4] = b[i] - b[i + 4]; }
        const float sc = 0.35355339f;
        float l = 0.f, r = 0.f;
        for (int i = 0; i < N; ++i)
        {
            const float in = (i & 1) ? xr : xl;
            line[i].push (c[i] * sc + in * 0.35f);
            if (i & 1) r += (i & 2 ? -rd[i] : rd[i]); else l += (i & 2 ? -rd[i] : rd[i]);
        }
        outL = l * 0.5f; outR = r * 0.5f;
    }
private:
    DelayLine line[N]; Allpass ap_[4]; DelayLine pre;
    float baseLen[N] {}, damp[N] {}, phase[N] {}, lfoRate[N] {};
    std::array<float, N> fb {};
    double sr = 44100; float lenScale = 1.f, rt60 = 3.f, dampA = 0.5f, preSamples = 0.f;
};
}
