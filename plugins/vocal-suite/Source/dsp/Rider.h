#pragma once
// Vocal rider: slow, transparent level automation that keeps a vocal at a target level
// before the compressor sees it. Plain C++17, no JUCE, allocation-free.

#include "Chain.h"

namespace vs::dsp
{
class VocalRider
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        msA = 1.0f - std::exp (-1.0f / (0.10f * (float) sr));   // ~100 ms energy window
        reset();
    }
    void reset() { ms = 0.0f; gainDb = 0.0f; levelDb = -90.0f; }

    // speed01: 0 slow (about 450 ms), 1 fast (about 45 ms)
    void set (bool on_, float targetDb_, float rangeDb_, float speed01, float gateDb_)
    {
        on = on_;
        targetDb = targetDb_;
        rangeDb = std::max (0.0f, rangeDb_);
        gateDb = gateDb_;
        const float s = std::clamp (speed01, 0.0f, 1.0f);
        const float tc = 0.45f * std::pow (0.1f, s);             // 450 ms .. 45 ms
        downA = 1.0f - std::exp (-1.0f / (tc * (float) sr));       // reducing gain on loud words
        upA = 1.0f - std::exp (-1.0f / (tc * 1.6f * (float) sr));  // lifting quiet words a little slower
    }

    // Returns the linear gain for this sample from the level of (l, r). Call once per sample.
    float process (float l, float r)
    {
        const float e = 0.5f * (l * l + r * r);
        ms += msA * (e - ms);
        levelDb = 10.0f * std::log10 (ms + 1.0e-12f);

        float goal;
        float a;
        if (! on) { goal = 0.0f; a = 0.002f; }                               // release to unity
        else if (levelDb < gateDb) { goal = gainDb * 0.9995f; a = 1.0f; }    // below the gate: hold, creep to 0 dB
        else
        {
            goal = std::clamp (targetDb - levelDb, -rangeDb, rangeDb);
            a = goal < gainDb ? downA : upA;
        }
        gainDb += a * (goal - gainDb);
        return on || std::abs (gainDb) > 0.001f ? dbToLin (gainDb) : 1.0f;
    }

    float getGainDb() const { return gainDb; }
    float getLevelDb() const { return levelDb; }

private:
    double sr = 48000.0;
    bool on = false;
    float targetDb = -20.0f, rangeDb = 6.0f, gateDb = -52.0f;
    float msA = 0.0f, downA = 0.0f, upA = 0.0f;
    float ms = 0.0f, gainDb = 0.0f, levelDb = -90.0f;
};
} // namespace vs::dsp
