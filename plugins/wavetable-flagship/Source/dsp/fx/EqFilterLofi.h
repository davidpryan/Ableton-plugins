#pragma once
#include "dsp/Filter.h"
#include "dsp/fx/FxCommon.h"

namespace tessera::fx
{

/** Three-band EQ: low shelf, peaking mid, high shelf. */
class EqEffect : public Effect
{
public:
    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const float* values, const FxContext& ctx) override;

private:
    double sr = 48000.0;
    bool primed = false;
    Biquad low, mid, high;
    Smooth lf, lg, mf, mg, mq, hf, hg;
};

/** The multimode filter (shared with the voices) as a global effect. */
class FilterEffect : public Effect
{
public:
    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const float* values, const FxContext& ctx) override;

private:
    double sr = 48000.0;
    bool primed = false;
    int lastType = -1;
    MultiFilter filter;
    Smooth cutoff, res, drive, morph, mix;
};

/** Bit crusher, sample-rate reducer, hiss and wow/flutter. */
class LoFiEffect : public Effect
{
public:
    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const float* values, const FxContext& ctx) override;

private:
    double sr = 48000.0;
    bool primed = false;
    DelayLine wowLine[2];
    float wowPhase[3] {};
    float hold[2] {}, holdPhase = 0.0f, hissState[2] {};
    Noise noise[2];
    Smooth bits, rateHz, noiseAmt, wow, mix;
};

} // namespace tessera::fx
