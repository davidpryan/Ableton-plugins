#pragma once

#include "params/Parameters.h"
#include <vector>

namespace tessera
{

/** Zero-delay-feedback state-variable filter core (Simper/Cytomic form), one channel. */
struct SvfCore
{
    float ic1 = 0, ic2 = 0;
    void reset() noexcept { ic1 = ic2 = 0; }

    // returns lp, bp, hp through refs
    inline void tick (float v0, float a1, float a2, float a3, float k, float& lp, float& bp, float& hp) noexcept
    {
        const float v3 = v0 - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        lp = v2; bp = v1; hp = v0 - k * v1 - v2;
    }

    inline void tickDirty (float v0, float a1, float a2, float a3, float k, float& lp, float& bp, float& hp) noexcept
    {
        tick (v0, a1, a2, a3, k, lp, bp, hp);
        // soft-saturate the integrator states for an aggressive, self-limiting resonance
        ic1 = fastTanh (ic1);
    }

    static inline float fastTanh (float x) noexcept
    {
        x = juce::jlimit (-4.5f, 4.5f, x);
        const float x2 = x * x;
        return x * (27.0f + x2) / (27.0f + 9.0f * x2);
    }
};

/**
    The multi-mode stereo filter used per voice and in the FX filter.

    Call prepare() once, setType() when the type changes, setParams() whenever cutoff etc. change
    (typically every few samples), then process() per sample.
*/
class MultiFilter
{
public:
    void prepare (double sampleRate);
    void reset() noexcept;

    void setType (FilterType t) noexcept;
    FilterType getType() const noexcept { return type; }

    /** cutoff in Hz, resonance/drive/morph 0..1 */
    void setParams (float cutoffHz, float resonance, float drive, float morph) noexcept;

    void process (float& left, float& right) noexcept;

    /** Magnitude response in dB at numPoints log-spaced frequencies between minHz and maxHz (message thread). */
    static void computeResponse (FilterType type, float cutoff, float res, float drive, float morph, double sampleRate,
                                 float* magnitudesDb, int numPoints, float minHz = 20.0f, float maxHz = 20000.0f);

private:
    float processChannel (int ch, float x) noexcept;

    FilterType type = FilterType::LP24;
    double sr = 48000.0;
    float invSr = 1.0f / 48000.0f;

    // shared coefficients
    float cutoff = 1000.0f, res = 0.1f, drive = 0.0f, morph = 0.5f;
    float g = 0.1f, k = 1.4f, a1 = 0, a2 = 0, a3 = 0, k2 = 1.4f, b1 = 0, b2 = 0, b3 = 0;
    float driveGain = 1.0f, driveComp = 1.0f;

    // per channel state
    SvfCore svf[2][2];             // [channel][stage]
    SvfCore formant[2][3];
    float formantA1[3] {}, formantA2[3] {}, formantA3[3] {}, formantK[3] {}, formantGain[3] {};
    float ladder[2][4] {};
    float ladderG = 0.1f, ladderK = 0.0f;
    float allpass[2][12] {};
    float apCoef[12] {};
    float phaserFb[2] {};
    float phaserFeedback = 0.0f;

    std::vector<float> comb[2];
    int combWrite = 0;
    float combDelay = 100.0f, combFeedback = 0.0f, combDamp = 0.0f, combLp[2] {};
};

} // namespace tessera
