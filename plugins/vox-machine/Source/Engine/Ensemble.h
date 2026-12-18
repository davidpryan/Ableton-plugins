#pragma once
// Three-phase string-machine style ensemble (slow + fast modulated delays), stereo.

#include "Dsp.h"
#include <vector>

namespace vm::dsp
{
class Ensemble
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        size = 1;
        while (size < (int) (0.04 * sr)) size <<= 1;
        bufL.assign ((size_t) size, 0.0f);
        bufR.assign ((size_t) size, 0.0f);
        reset();
    }
    void reset()
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        pos = 0;
        slow = fast = 0;
    }

    void process (float* left, float* right, int numSamples, float amount)
    {
        if (amount <= 0.001f && lastAmount <= 0.001f) { lastAmount = amount; return; }
        const int mask = size - 1;
        const float slowInc = 0.62f / (float) sr, fastInc = 5.7f / (float) sr;
        const float base = 0.009f * (float) sr, slowDepth = 0.0032f * (float) sr, fastDepth = 0.00035f * (float) sr;
        const float step = (amount - lastAmount) / (float) std::max (1, numSamples);
        float amt = lastAmount;
        for (int n = 0; n < numSamples; ++n)
        {
            amt += step;
            bufL[(size_t) pos] = left[n];
            bufR[(size_t) pos] = right[n];
            slow += slowInc; if (slow >= 1.0f) slow -= 1.0f;
            fast += fastInc; if (fast >= 1.0f) fast -= 1.0f;
            float wl = 0, wr = 0;
            for (int t = 0; t < 3; ++t)
            {
                const float ph = (float) t / 3.0f;
                const float ml = std::sin (kTwoPi * (slow + ph)) * slowDepth + std::sin (kTwoPi * (fast + ph)) * fastDepth;
                const float mr = std::sin (kTwoPi * (slow + ph + 0.5f)) * slowDepth + std::sin (kTwoPi * (fast + ph + 0.25f)) * fastDepth;
                wl += read (bufL, (float) pos - (base + ml), mask);
                wr += read (bufR, (float) pos - (base + mr), mask);
            }
            wl *= (1.0f / 3.0f);
            wr *= (1.0f / 3.0f);
            const float dryG = 1.0f - 0.45f * amt, wetG = 0.9f * amt;
            left[n] = left[n] * dryG + wl * wetG;
            right[n] = right[n] * dryG + wr * wetG;
            pos = (pos + 1) & mask;
        }
        lastAmount = amount;
    }

private:
    static float read (const std::vector<float>& b, float p, int mask)
    {
        const float fl = std::floor (p);
        const int i0 = ((int) fl) & mask;
        const float t = p - fl;
        return b[(size_t) i0] + t * (b[(size_t) ((i0 + 1) & mask)] - b[(size_t) i0]);
    }
    double sr = 48000.0;
    int size = 2048, pos = 0;
    float slow = 0, fast = 0, lastAmount = 0;
    std::vector<float> bufL, bufR;
};
} // namespace vm::dsp
