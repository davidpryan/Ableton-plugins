// Loudness inflator: a polynomial waveshaper that raises perceived loudness with very little audible
// distortion, with an adjustable curve, an optional 0 dBFS clip and an optional three-band split.
#pragma once
#include "AnalogDsp.h"

namespace analog
{
// effect 0..1, curve -0.5..0.5 (negative = gentler shoulder, positive = fuller), clip at 0 dBFS
inline float inflate(float x, float effect, float curve, bool clip)
{
    float s = clip ? clampf(x, -1.0f, 1.0f) : x;
    const float a = 1.5f + curve, b = -(curve + curve), c = curve - 0.5f;
    const float d = 0.0625f - curve * 0.25f + curve * curve * 0.25f;
    const float s1 = std::abs(s), s2 = s1 * s1, s3 = s2 * s1, s4 = s2 * s2;
    float y;
    if (s1 >= 2.0f) y = 0.0f;
    else if (s1 > 1.0f) y = 2.0f * s1 - s2;
    else y = a * s1 + b * s2 + c * s3 - d * (s2 - 2.0f * s3 + s4);
    y = s < 0.0f ? -y : y;
    return s + (y - s) * effect;
}

class Inflator
{
public:
    struct Params { float effect = 0.5f, curve = 0.0f; bool clip = true, split = false; };
    void prepare(double fs)
    {
        for (int c = 0; c < 2; ++c) { lo[c].setCutoff(240.0, fs); mid[c].setCutoff(2400.0, fs); }
        reset();
    }
    void reset() { for (int c = 0; c < 2; ++c) { lo[c].reset(); mid[c].reset(); } }
    void setParams(const Params& np) { p = np; }

    // drive: linear input gain. The inflator is level-dependent by design, so the input gain is undone
    // after the curve at low level (the curve itself adds the loudness).
    inline float processChannel(int c, float x, float drive)
    {
        const float u = x * drive;
        float y;
        if (p.split)
        {
            // complementary split: the three bands always sum back to the input exactly
            const float l = lo[c].lp(u), rest = u - l, m = mid[c].lp(rest), h = rest - m;
            y = inflate(l, p.effect, p.curve, false) + inflate(m, p.effect, p.curve, false) + inflate(h, p.effect, p.curve, false);
            if (p.clip) y = clampf(y, -1.0f, 1.0f);
        }
        else y = inflate(u, p.effect, p.curve, p.clip);
        return y / std::max(drive, 1.0e-3f);
    }
    inline void process(float& l, float& r, float drive, bool mono)
    {
        l = processChannel(0, l, drive);
        r = mono ? l : processChannel(1, r, drive);
    }

private:
    Params p;
    OnePole lo[2], mid[2];
};
} // namespace analog
