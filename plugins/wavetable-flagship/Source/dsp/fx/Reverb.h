#pragma once
#include "dsp/fx/FxCommon.h"

namespace tessera::fx
{

/** 8-line feedback delay network (Hadamard mixing) with input diffusion, damping, modulation and freeze. */
class ReverbEffect : public Effect
{
public:
    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const float* values, const FxContext& ctx) override;
    double getTailSeconds() const override { return tail.load(); }

private:
    static constexpr int N = 8;
    static constexpr int kSub = 16;
    double sr = 48000.0;
    bool primed = false;
    DelayLine line[N], pre[2];
    Allpass diffuse[2][4];
    float lp[N] {}, curLen[N] {}, lenEnd[N] {}, modPhase[N] {};
    Biquad lowCut;
    Smooth size, decay, preMs, damp, lowHz, width, modAmt, freeze, mix;
    std::atomic<double> tail { 4.0 };
};

} // namespace tessera::fx
