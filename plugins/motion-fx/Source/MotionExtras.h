#pragma once
// Motion FX wave 2: tremolo, auto-pan, stutter edit, macro morph and the glitch randomizer.
// JUCE-free (it only needs Ring/Rng-style helpers it defines itself) so Tests/engine_test.cpp can drive it.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace motion
{
namespace extras
{
constexpr float kPi = 3.14159265358979f;

// ------------------------------------------------------------------ LFO
enum LfoShape { LfoSine, LfoTriangle, LfoSquare, LfoRampUp, LfoRampDown, LfoSampleHold, NumLfoShapes };

struct Xor32
{
    uint32_t s = 0x2545F491u;
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float uni() { return (float) (next() >> 8) * (1.f / 16777216.f); }
};

// Bipolar value (-1..1) of a cyclic shape at phase 0..1. Sample and hold needs the held value.
inline float lfoShape (int shape, double phase, float held)
{
    const float p = (float) (phase - std::floor (phase));
    switch (shape)
    {
        case LfoSine:     return std::sin (2.f * kPi * p);
        case LfoTriangle: return p < 0.5f ? 4.f * p - 1.f : 3.f - 4.f * p;
        case LfoSquare:   return p < 0.5f ? 1.f : -1.f;
        case LfoRampUp:   return 2.f * p - 1.f;
        case LfoRampDown: return 1.f - 2.f * p;
        default:          return held;
    }
}

// One free-running or host-locked LFO with a short smoother so square and sample-and-hold shapes don't click.
struct Lfo
{
    double phase = 0.0;
    int64_t lastCycle = INT64_MIN;
    float held = 0.f, smoothed = 0.f;
    Xor32 rng;

    void reset() { phase = 0.0; lastCycle = INT64_MIN; held = smoothed = 0.f; }

    // sync: locked to ppqNow (the host position, or the internal clock when stopped); otherwise free-runs at `hz`.
    float tick (int shape, bool sync, double beats, double hz, double ppqNow, double offset, double sr, float smoothCoef)
    {
        double ph;
        if (sync) ph = ppqNow / std::max (1.0e-3, beats);
        else
        {
            phase += std::clamp (hz, 0.01, 50.0) / sr;
            phase -= std::floor (phase);
            ph = phase;
        }
        const int64_t cyc = (int64_t) std::floor (ph + offset);
        if (cyc != lastCycle) { lastCycle = cyc; held = 2.f * rng.uni() - 1.f; }
        const float v = lfoShape (shape, ph + offset, held);
        smoothed += (v - smoothed) * smoothCoef;
        return smoothed;
    }
};

// ------------------------------------------------------------------ stutter edit
// Captures the slice that just played when it engages, then loops it with an optional gate,
// per-repeat decay, speed-up and reverse. Fades of ~2 ms at every repeat edge keep it click-free.
struct Stutter
{
    std::vector<float> buf[2];
    int64_t mask = 0, writePos = 0;
    bool engaged = false;
    double startPos = 0.0;
    int64_t t = 0, curLen = 1, sliceLen = 1;
    int repeatIdx = 0;
    float amt = 0.f;

    void prepare (double sr)
    {
        int n = 1;
        while (n < (int) (sr * 4.0)) n <<= 1;
        for (auto& b : buf) b.assign ((size_t) n, 0.f);
        mask = n - 1;
        reset();
    }
    void reset()
    {
        for (auto& b : buf) std::fill (b.begin(), b.end(), 0.f);
        writePos = 0; engaged = false; t = 0; repeatIdx = 0; amt = 0.f;
    }

    inline float at (int c, int64_t pos) const { return buf[c][(size_t) (pos & mask)]; }

    struct Settings
    {
        bool on = false;
        float beats = 0.125f;   // slice length in beats
        float gate = 1.f;       // fraction of each repeat that sounds
        float decay = 0.f;      // 0..1: each repeat gets quieter
        float accel = 0.f;      // 0..1: each repeat gets shorter (speeds up)
        bool reverse = false;
        float mix = 1.f;
    };

    void process (float& l, float& r, const Settings& s, double spb, double sr, float fastCoef, float mixSmoothed)
    {
        ++writePos;
        buf[0][(size_t) (writePos & mask)] = l;
        buf[1][(size_t) (writePos & mask)] = r;
        const float target = s.on ? 1.f : 0.f;
        amt += (target - amt) * fastCoef;
        if (! s.on && amt < 1.0e-4f) { amt = 0.f; engaged = false; return; }

        const int64_t maxLen = (int64_t) (3.5 * sr);
        if (s.on && ! engaged)
        {
            engaged = true;
            sliceLen = std::clamp<int64_t> ((int64_t) (std::max (0.01f, s.beats) * spb), 64, maxLen);
            startPos = (double) (writePos - sliceLen);
            t = 0; repeatIdx = 0; curLen = sliceLen;
        }
        if (! engaged) return;

        const float fade = (float) std::max (8.0, 0.002 * sr);
        if (t >= curLen)
        {   // next repeat
            t = 0; ++repeatIdx;
            const double shrink = std::pow (1.0 - 0.3 * (double) std::clamp (s.accel, 0.f, 1.f), (double) std::min (repeatIdx, 24));
            curLen = std::clamp<int64_t> ((int64_t) ((double) sliceLen * shrink), 64, sliceLen);
        }
        const int64_t on = std::max<int64_t> (16, (int64_t) ((float) curLen * std::clamp (s.gate, 0.05f, 1.f)));
        float wl = 0.f, wr = 0.f;
        if (t < on)
        {
            const int64_t src = s.reverse ? (curLen - 1 - t) : t;
            const double pos = startPos + (double) src;
            const int64_t ip = (int64_t) pos;
            float e = std::min (1.f, std::min ((float) t + 1.f, (float) (on - t)) / fade);
            e *= (float) std::pow (1.0 - 0.4 * (double) std::clamp (s.decay, 0.f, 1.f), (double) std::min (repeatIdx, 24));
            wl = at (0, ip) * e; wr = at (1, ip) * e;
        }
        ++t;
        const float a = amt * mixSmoothed;
        l += (wl - l) * a;
        r += (wr - r) * a;
    }
};

// ------------------------------------------------------------------ macro morph
// A 2D pad blends four corner scenes (bilinear). Each scene sets kMorphDest destination values
// (all 0..1); the result is blended on top of the knob values by `amount`.
constexpr int kMorphDest = 8;
using Scene = std::array<float, kMorphDest>;
enum Corner { BottomLeft, TopLeft, TopRight, BottomRight, NumCorners };

inline Scene morphBlend (const std::array<Scene, NumCorners>& sc, float x, float y)
{
    x = std::clamp (std::isfinite (x) ? x : 0.f, 0.f, 1.f);
    y = std::clamp (std::isfinite (y) ? y : 0.f, 0.f, 1.f);
    Scene out {};
    for (int d = 0; d < kMorphDest; ++d)
    {
        const float bottom = sc[BottomLeft][(size_t) d] + (sc[BottomRight][(size_t) d] - sc[BottomLeft][(size_t) d]) * x;
        const float top = sc[TopLeft][(size_t) d] + (sc[TopRight][(size_t) d] - sc[TopLeft][(size_t) d]) * x;
        out[(size_t) d] = bottom + (top - bottom) * y;
    }
    return out;
}

// ------------------------------------------------------------------ glitch randomizer
// Deterministic for a given seed. density = share of steps that fire, variety = how many different effects
// are used (0 = just Repeat, 1 = all of them), mutate = share of steps that change (1 = full re-roll).
// `lockMask` bit i keeps step i untouched. Effects are 1..numFx-1 (0 is Off).
inline std::array<int, 16> randomizePattern (const std::array<int, 16>& current, uint32_t seed, float density, float variety,
                                             float mutate, int numFx, uint32_t lockMask = 0)
{
    Xor32 r;
    r.s = seed * 2654435761u + 0x9E3779B9u;
    for (int i = 0; i < 4; ++i) r.next();
    const int usable = std::clamp (1 + (int) std::lround (std::clamp (variety, 0.f, 1.f) * (float) (numFx - 2)), 1, numFx - 1);
    // fixed priority order so low variety favours the musical effects (Repeat, Reverse, Gate, Tape Stop ...)
    static const int order[] = { 1, 2, 7, 3, 5, 6, 4, 8 };
    auto out = current;
    for (int i = 0; i < 16; ++i)
    {
        const bool roll = r.uni() < std::clamp (mutate, 0.f, 1.f);
        const bool fire = r.uni() < std::clamp (density, 0.f, 1.f);
        const int pick = order[r.next() % (uint32_t) usable];
        if ((lockMask >> i) & 1u) continue;
        if (! roll) continue;
        out[(size_t) i] = fire ? std::clamp (pick, 1, numFx - 1) : 0;
    }
    return out;
}
} // namespace extras
} // namespace motion
