// Fuzz transfer curves (memoryless). Each is scaled to roughly unity slope at the origin where the
// circuit allows, so they can sit behind a drive control.
#pragma once
#include "AnalogDsp.h"
#include "Tube.h"

namespace analog
{
// Germanium two-transistor fuzz: biased, soft on one side and hard on the other, and it sputters
// around zero when starved (gate 0..1).
inline float germaniumFuzz(float x, float bias, float gate)
{
    const float u = x + bias;
    auto f = [](float v) { return v >= 0.0f ? kneeCurve(v, 3.0f) : 0.6f * kneeCurve(v / 0.6f, 1.6f); };
    float y = (f(u) - f(bias)) / 1.0f;
    if (gate > 0.0f)
    {
        const float t = 0.05f * gate, a2 = x * x;
        y *= a2 / (a2 + t * t);
    }
    return y;
}

// Op-amp/diode "muff" fuzz: two cascaded clipping stages, very compressed and sustaining.
inline float muffFuzz(float x)
{
    auto diode = [](float v) { return v / std::pow(1.0f + std::pow(std::abs(v), 2.5f), 0.4f); };
    return 0.55f * diode(6.0f * diode(x));
}

// Octave fuzz: full-wave rectification blended with the fundamental, then clipped. Adds an octave up.
inline float octaveFuzz(float x)
{
    return 0.5f * kneeCurve(1.5f * std::abs(x), 4.0f) + 0.5f * kneeCurve(x, 4.0f);
}
} // namespace analog
