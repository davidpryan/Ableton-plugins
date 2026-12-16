#pragma once
// Ghost Voice "Hyper" chain: the hyperpop vocal finish. Plain C++17, no JUCE.
//
//   in --> Crush (sample-rate hold + bit reduction)
//      --> Shine (high-passed saturation added back on top, a bright exciter)
//      --> Smash (hard drive into a soft clipper with makeup)
//      --> blend by the master amount
//
// Each stage is scaled by the master amount so Hyper = 0 is a bit-exact bypass.

#include <algorithm>
#include <cmath>

namespace gv::dsp
{
class HyperChain
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        hpA = std::exp (-2.0f * 3.14159265f * 2200.0f / (float) sr);
        smoothA = std::exp (-1.0f / (float) (0.03 * sr));
        reset();
    }

    void reset()
    {
        for (int c = 0; c < 2; ++c) { held[c] = 0.0f; lp[c] = 0.0f; }
        counter = 0.0f;
        sMaster = sCrush = sShine = sSmash = 0.0f;
    }

    // All arguments 0..1. Call once per sample (or per sub-block) before process().
    void setTargets (float master, float crush, float shine, float smash)
    {
        tMaster = master; tCrush = crush; tShine = shine; tSmash = smash;
    }

    bool isActive() const { return tMaster > 1.0e-4f || sMaster > 1.0e-4f; }

    void process (float& l, float& r)
    {
        sMaster += (1.0f - smoothA) * (tMaster - sMaster);
        sCrush  += (1.0f - smoothA) * (tCrush  - sCrush);
        sShine  += (1.0f - smoothA) * (tShine  - sShine);
        sSmash  += (1.0f - smoothA) * (tSmash  - sSmash);
        const float m = sMaster;
        if (m < 1.0e-4f) return;

        const float dryL = l, dryR = r;
        const float crush = sCrush * m, shine = sShine * m, smash = sSmash * m;

        // ---- Crush: fractional sample hold (1x .. ~14x at 48 kHz) and 16 -> 4 bits
        if (crush > 1.0e-3f)
        {
            const float period = 1.0f + crush * crush * 13.0f * (float) (sr / 48000.0);
            counter += 1.0f;
            if (counter >= period) { counter -= period; held[0] = l; held[1] = r; }
            const float mixAmt = std::min (1.0f, crush * 5.0f);
            const float levels = std::exp2 (std::round (16.0f - 12.0f * crush) - 1.0f);
            auto q = [levels] (float x) { return std::round (std::clamp (x, -1.0f, 1.0f) * levels) / levels; };
            l += mixAmt * (q (held[0]) - l);
            r += mixAmt * (q (held[1]) - r);
        }
        else
        {
            held[0] = l; held[1] = r; counter = 0.0f;
        }

        // ---- Shine: saturated high band added on top
        if (shine > 1.0e-3f)
        {
            const float drive = 2.0f + 6.0f * shine;
            float* in[2] = { &l, &r };
            for (int c = 0; c < 2; ++c)
            {
                lp[c] = *in[c] + hpA * (lp[c] - *in[c]);
                const float hi = *in[c] - lp[c];
                *in[c] += shine * (1.0f * std::tanh (hi * drive) + 1.0f * hi);
            }
        }
        else
        {
            lp[0] = l; lp[1] = r;
        }

        // ---- Smash: up to ~22 dB into a soft clip, level-matched
        if (smash > 1.0e-3f)
        {
            const float g = 1.0f + smash * 12.0f;
            const float norm = 1.0f / std::tanh (0.45f * g);
            const float mixAmt = std::min (1.0f, smash * 5.0f);
            const float sl = std::tanh (l * g) * 0.45f * norm * 1.2f;
            const float sr2 = std::tanh (r * g) * 0.45f * norm * 1.2f;
            l += mixAmt * (sl - l);
            r += mixAmt * (sr2 - r);
        }

        // keep the whole chain inside a sane ceiling
        l = std::clamp (l, -4.0f, 4.0f);
        r = std::clamp (r, -4.0f, 4.0f);

        // master blend (parallel) so the macro also works as a wet/dry for the chain
        const float b = std::min (1.0f, m * 1.6f);
        l = dryL + b * (l - dryL);
        r = dryR + b * (r - dryR);
    }

private:
    double sr = 48000.0;
    float hpA = 0.8f, smoothA = 0.999f;
    float held[2] { 0.0f, 0.0f }, lp[2] { 0.0f, 0.0f };
    float counter = 0.0f;
    float tMaster = 0, tCrush = 0.5f, tShine = 0.5f, tSmash = 0.5f;
    float sMaster = 0, sCrush = 0, sShine = 0, sSmash = 0;
};
} // namespace gv::dsp
