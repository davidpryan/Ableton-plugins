#pragma once
// Ad-lib throw chain and sheen chain for the Vocal Suite. Plain C++17, no JUCE, allocation-free.

#include "Chain.h"

namespace vs::dsp
{
// Ad-lib chain: a parallel bus that turns the vocal into a filtered, gritty, widened and echoed ad-lib,
// ducked by the lead so it blooms in the gaps. Styles: 0 Phone, 1 Radio, 2 Bright, 3 Dark.
class AdlibChain
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        delay.prepare (sr);
        wide.prepare (sr);
        envA = std::exp (-1.0f / (0.008f * (float) sr));
        envR = std::exp (-1.0f / (0.220f * (float) sr));
        reset();
    }
    void reset()
    {
        delay.reset(); wide.reset();
        for (auto& b : f1) b.reset();
        for (auto& b : f2) b.reset();
        sat.reset(); env = 0.0f; lastStyle = -1; lastTone = -1.0f;
    }
    void set (int style_, float tone01, float grit01, float beats, double bpm, float feedback01, float width01, float duck01)
    {
        style = std::clamp (style_, 0, 3);
        tone = std::clamp (tone01, 0.0f, 1.0f);
        drive = 1.0f + 7.0f * std::clamp (grit01, 0.0f, 1.0f);
        width = std::clamp (width01, 0.0f, 1.0f);
        duck = std::clamp (duck01, 0.0f, 1.0f);
        delay.set (beats, bpm, feedback01);
        wide.set (width, 0.6f);
        if (style != lastStyle || tone != lastTone)
        {
            lastStyle = style; lastTone = tone;
            switch (style)
            {
                case 0: f1[0].setBandPass (sr, 500.0 * std::pow (6.0, tone), 1.6); f2[0].setBandPass (sr, 500.0 * std::pow (6.0, tone), 1.6); break;
                case 1: f1[0].setBandPass (sr, 450.0 * std::pow (7.0, tone), 0.55); f2[0].setHighPass (sr, 120.0); break;
                case 2: f1[0].setHighPass (sr, 250.0 * std::pow (12.0, tone)); f2[0].setHighPass (sr, 250.0 * std::pow (12.0, tone)); break;
                default: f1[0].setHighPass (sr, 120.0); f2[0].setBandPass (sr, 800.0 * std::pow (7.5, tone), 0.45); break;
            }
        }
    }
    // mid in; adds the bus (before level) to outL/outR. leadLevel is |lead| used for ducking.
    void process (float mid, float leadLevel, float& outL, float& outR)
    {
        const float a = leadLevel > env ? envA : envR;
        env = leadLevel + a * (env - leadLevel);
        const float duckGain = 1.0f - duck * std::min (1.0f, env * 18.0f);

        float y = f2[0].process (f1[0].process (mid));
        y = sat.process (y * drive) * (1.0f / std::sqrt (drive)) * 1.4f;

        float wl = 0.0f, wr = 0.0f;
        delay.process (y, wl, wr);
        float dl = 0.0f, dr = 0.0f;
        wide.process (y, width, dl, dr);
        outL += duckGain * (0.45f * y * (1.0f - 0.5f * width) + dl + 0.8f * wl);
        outR += duckGain * (0.45f * y * (1.0f - 0.5f * width) + dr + 0.8f * wr);
    }
private:
    double sr = 48000.0;
    int style = 0, lastStyle = -1;
    float tone = 0.5f, lastTone = -1.0f, drive = 2.0f, width = 0.8f, duck = 0.6f;
    float env = 0.0f, envA = 0.0f, envR = 0.0f;
    std::array<Biquad, 1> f1, f2;
    AdaaTanh sat;
    PingPongDelay delay;
    Doubler wide;
};

// Sheen chain: high-band harmonic excitement plus a slow micro-detune shimmer spread left/right.
class SheenChain
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& d : line) d.init ((int) (0.04 * sr));
        reset();
    }
    void reset()
    {
        for (auto& d : line) d.clear();
        for (auto& b : hpA) b.reset();
        for (auto& b : hpB) b.reset();
        sat.reset(); phase = 0.0; lastFreq = -1.0f;
    }
    void set (float freqHz, float shimmer01)
    {
        shimmer = std::clamp (shimmer01, 0.0f, 1.0f);
        if (freqHz != lastFreq)
        {
            lastFreq = freqHz;
            hpA[0].setHighPass (sr, freqHz, 0.7071); hpA[1] = hpA[0];
            hpB[0].setHighPass (sr, freqHz * 1.3, 0.7071);
        }
    }
    // mid in; adds the sheen (before level) to outL / outR
    void process (float mid, float& outL, float& outR)
    {
        const float band = hpA[0].process (mid);
        float ex = sat.process (band * 6.0f) * 0.22f;       // adds upper harmonics of the band
        ex = hpB[0].process (ex);                           // drop the low intermod products
        const float hf = ex + 0.5f * band;

        // two slowly modulated short delays, opposite phase: a gentle micro-detune shimmer
        phase += 1.0 / sr; if (phase > 1000.0) phase -= 1000.0;
        const float depth = (0.3f + 1.7f * shimmer) * 0.001f * (float) sr;
        const float base = 0.011f * (float) sr;
        const float lA = (float) std::sin (2.0 * kPiD * 0.31 * phase), lB = (float) std::sin (2.0 * kPiD * 0.43 * phase + 2.1);
        line[0].push (hf); line[1].push (hf);
        const float sL = line[0].read (std::max (2.0f, base + depth * lA));
        const float sR = line[1].read (std::max (2.0f, base + depth * lB));
        outL += 0.55f * hf + shimmer * sL;
        outR += 0.55f * hf + shimmer * sR;
    }
private:
    double sr = 48000.0, phase = 0.0;
    float shimmer = 0.3f, lastFreq = -1.0f;
    std::array<Biquad, 2> hpA, hpB;
    std::array<DelayLine, 2> line;
    AdaaTanh sat;
};
} // namespace vs::dsp
