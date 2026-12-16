#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <cmath>
#include <vector>
#include <algorithm>

// Mod Lab DSP: chorus, ensemble, flanger, phaser, dimension and disperser.
// Everything is plain float maths so it can be unit-tested without a host.
namespace modlab
{
enum Mode { Chorus = 0, Ensemble, Flanger, Phaser, Dimension, Disperser, NumModes };

struct Params
{
    int mode = Chorus;
    float rate = 0.6f;      // Hz
    float depth = 0.5f;     // 0..1
    float delayMs = 12.f;   // centre delay for the delay-line modes
    float freq = 800.f;     // centre frequency for phaser / disperser
    float feedback = 0.f;   // -0.95..0.95
    int stages = 6;         // all-pass stages for phaser / disperser (2..32)
    float stereo = 0.5f;    // 0..1 LFO phase offset between channels (0..180 deg)
    float tone = 0.8f;      // 0..1, low-pass on the wet signal (1 = open)
    float mix = 0.5f;       // 0..1
};

class DelayLine
{
public:
    void prepare (double sr)
    {
        int n = 1; const int need = (int) (sr * 0.09) + 8;
        while (n < need) n <<= 1;
        buf.assign ((size_t) n, 0.f); mask = n - 1; w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.f); w = 0; }
    void push (float x) { w = (w + 1) & mask; buf[(size_t) w] = x; }
    // cubic Hermite read, d = delay in samples (>= 1)
    float read (float d) const
    {
        d = juce::jlimit (1.f, (float) mask - 3.f, d);
        const int i = (int) d; const float f = d - (float) i;
        const float y0 = at (i - 1), y1 = at (i), y2 = at (i + 1), y3 = at (i + 2);
        const float c0 = y1, c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + c0;
    }
private:
    float at (int d) const { return buf[(size_t) ((w - d) & mask)]; }
    std::vector<float> buf; int mask = 0, w = 0;
};

class ModEngine
{
public:
    static constexpr int maxStages = 32;

    void prepare (double rate)
    {
        sr = rate;
        for (auto& d : dl) d.prepare (rate);
        sDelay.reset (rate, 0.05); sDepth.reset (rate, 0.03); sFreq.reset (rate, 0.03); sMix.reset (rate, 0.03); sFb.reset (rate, 0.03);
        reset();
        primed = false;
    }
    void reset()
    {
        for (auto& d : dl) d.clear();
        for (auto& c : ch) { std::fill (std::begin (c.z), std::end (c.z), 0.f); c.lp = c.fbState = 0.f; }
        phase = 0.0; fastPhase = 0.0;
    }
    float getPhase() const { return (float) phase; }

    // Processes in place. r may alias l when the bus is mono.
    void process (float* l, float* r, int n, bool stereoBus, const Params& p)
    {
        if (! primed)
        {
            sDelay.setCurrentAndTargetValue (p.delayMs); sDepth.setCurrentAndTargetValue (p.depth);
            sFreq.setCurrentAndTargetValue (p.freq); sMix.setCurrentAndTargetValue (p.mix); sFb.setCurrentAndTargetValue (p.feedback);
            primed = true;
        }
        sDelay.setTargetValue (p.delayMs); sDepth.setTargetValue (p.depth); sFreq.setTargetValue (p.freq);
        sMix.setTargetValue (p.mix); sFb.setTargetValue (juce::jlimit (-0.95f, 0.95f, p.feedback));

        const double inc = juce::jlimit (0.001, 30.0, (double) p.rate) / sr;
        const float toneHz = 1000.f * std::pow (20.f, juce::jlimit (0.f, 1.f, p.tone));
        const float lpA = 1.f - std::exp (-juce::MathConstants<float>::twoPi * juce::jmin (toneHz, 0.45f * (float) sr) / (float) sr);
        const float off = 0.5f * juce::jlimit (0.f, 1.f, p.stereo);
        const int stages = juce::jlimit (2, maxStages, p.stages);
        const float msToS = (float) sr * 0.001f;

        for (int i = 0; i < n; ++i)
        {
            const float dMs = sDelay.getNextValue(), dep = sDepth.getNextValue(), fq = sFreq.getNextValue();
            const float mix = sMix.getNextValue(), fb = sFb.getNextValue();
            const float inL = l[i], inR = stereoBus ? r[i] : l[i];
            float wetL = 0.f, wetR = 0.f;

            auto lfo = [] (double ph) { return std::sin (juce::MathConstants<double>::twoPi * ph); };
            auto wrap = [] (double x) { return x - std::floor (x); };
            const double pL = phase, pR = wrap (phase + off);

            if (p.mode == Phaser || p.mode == Disperser)
            {
                const bool disp = p.mode == Disperser;
                const double ph[2] = { pL, pR };
                const float in[2] = { inL, inR };
                float out[2];
                for (int c = 0; c < 2; ++c)
                {
                    auto& s = ch[c];
                    const float m = (float) lfo (ph[c]) * dep * (disp ? 1.2f : 2.5f); // octaves
                    const float x0 = in[c] + fb * s.fbState;
                    float x = x0;
                    for (int k = 0; k < stages; ++k)
                    {
                        // disperser staggers the corner frequencies to smear the group delay
                        const float stag = disp ? std::pow (1.18f, (float) k - 0.5f * (float) stages) : 1.f;
                        const float f = juce::jlimit (20.f, 0.45f * (float) sr, fq * stag * std::exp2 (m));
                        const float t = std::tan (juce::MathConstants<float>::pi * f / (float) sr);
                        const float a = (1.f - t) / (1.f + t);
                        const float y = a * x + s.z[k];
                        s.z[k] = x - a * y;
                        x = y;
                    }
                    s.fbState = std::tanh (x);
                    s.lp += lpA * (x - s.lp);
                    out[c] = s.lp;
                }
                wetL = out[0]; wetR = stereoBus ? out[1] : out[0];
            }
            else
            {
                const float base = juce::jmax (0.05f, dMs) * msToS;
                float rl = 0.f, rr = 0.f;
                if (p.mode == Dimension)
                {
                    const float m = (float) lfo (pL) * dep * 0.12f, m2 = (float) lfo (pR) * dep * 0.12f;
                    const float tL1 = dl[0].read (base * (1.f + m)), tR1 = dl[1].read (base * (1.f + m2));
                    const float tL2 = dl[0].read (base * 1.7f * (1.f - m)), tR2 = dl[1].read (base * 1.7f * (1.f - m2));
                    rl = 0.75f * tL1 - 0.45f * tR2;
                    rr = 0.75f * tR1 - 0.45f * tL2;
                }
                else
                {
                    const float amp = dep * (p.mode == Flanger ? 0.9f : 0.5f) * base;
                    const int voices = p.mode == Ensemble ? 3 : (p.mode == Flanger ? 1 : 2);
                    const float norm = p.mode == Flanger ? 1.f : 1.f / std::sqrt ((float) voices);
                    for (int v = 0; v < voices; ++v)
                    {
                        const double vp = (double) v / (double) voices;
                        float mL = (float) lfo (wrap (pL + vp)), mR = (float) lfo (wrap (pR + vp));
                        float tapScale = 1.f;
                        if (p.mode == Ensemble)
                        {   // slow LFO plus a faster shimmer, each voice at a slightly different delay
                            mL = 0.8f * mL + 0.2f * (float) lfo (wrap (fastPhase + vp));
                            mR = 0.8f * mR + 0.2f * (float) lfo (wrap (fastPhase + off + vp));
                            tapScale = 1.f + 0.22f * (float) v;
                        }
                        else if (p.mode == Chorus && v == 1) tapScale = 1.15f;
                        rl += dl[0].read (base * tapScale + amp * mL);
                        rr += dl[1].read (base * tapScale + amp * mR);
                    }
                    rl *= norm; rr *= norm;
                }
                ch[0].lp += lpA * (rl - ch[0].lp); ch[1].lp += lpA * (rr - ch[1].lp);
                wetL = ch[0].lp; wetR = stereoBus ? ch[1].lp : ch[0].lp;
                const float fbl = p.mode == Dimension ? 0.f : fb;
                dl[0].push (inL + fbl * std::tanh (wetL));
                dl[1].push (inR + fbl * std::tanh (wetR));
            }

            // Phaser/disperser notch against the dry signal; delay modes sum.
            l[i] = inL + (wetL - inL) * mix;
            if (stereoBus) r[i] = inR + (wetR - inR) * mix;
            phase = wrap (phase + inc);
            fastPhase = wrap (fastPhase + inc * 5.3);
        }
    }

private:
    struct Chan { float z[maxStages] {}; float lp = 0.f, fbState = 0.f; };
    DelayLine dl[2];
    Chan ch[2];
    juce::SmoothedValue<float> sDelay, sDepth, sFreq, sMix, sFb;
    double sr = 44100.0, phase = 0.0, fastPhase = 0.0;
    bool primed = false;
};
} // namespace modlab
