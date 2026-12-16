#pragma once
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>

namespace uw
{
// Smooth bounded random walk in [-1, 1]: picks a new random target at `rate` Hz
// and glides to it with a smoothstep. Deterministic per seed.
struct Drift
{
    void seed (uint32_t s) { state = s ? s : 1u; prev = 0.f; target = next(); phase = 0.f; }
    float tick (float rateHz, double sr)
    {
        phase += rateHz / (float) sr;
        if (phase >= 1.f) { phase -= std::floor (phase); prev = target; target = next(); }
        const float t = phase * phase * (3.f - 2.f * phase);
        return prev + (target - prev) * t;
    }
private:
    float next() { state = state * 1664525u + 1013904223u; return (float) (state >> 8) / 8388608.f - 1.f; }
    uint32_t state = 1; float prev = 0.f, target = 0.f, phase = 0.f;
};

// Delay line with cubic Hermite interpolation.
struct DelayLine
{
    void prepare (int size) { n = size; buf.assign ((size_t) n, 0.f); w = 0; }
    void reset() { std::fill (buf.begin(), buf.end(), 0.f); w = 0; }
    void push (float x) { buf[(size_t) w] = x; if (++w >= n) w = 0; }
    float read (float d) const
    {
        float pos = (float) w - 1.f - d;
        while (pos < 0.f) pos += (float) n;
        const int i1 = (int) pos; const float f = pos - (float) i1;
        auto at = [this] (int i) { i %= n; if (i < 0) i += n; return buf[(size_t) i]; };
        const float y0 = at (i1 - 1), y1 = at (i1), y2 = at (i1 + 1), y3 = at (i1 + 2);
        const float c0 = y1, c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + c0;
    }
private:
    std::vector<float> buf; int n = 1, w = 0;
};

// TPT state-variable low-pass followed by a one-pole low-pass (18 dB/oct "underwater" slope).
struct WaterFilter
{
    void reset() { ic1 = ic2 = lp1 = 0.f; }
    void process (float x, float fc, float q, double sr, float& out)
    {
        const float g = std::tan (3.14159265f * fc / (float) sr), k = 1.f / q;
        const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
        const float gg = g / (1.f + g);
        const float v = gg * (v2 - lp1); const float y = lp1 + v; lp1 = y + v;
        out = y;
    }
private:
    float ic1 = 0.f, ic2 = 0.f, lp1 = 0.f;
};
}
