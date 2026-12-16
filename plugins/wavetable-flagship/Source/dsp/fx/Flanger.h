#pragma once
#include "dsp/fx/FxCommon.h"

namespace tessera::fx
{

/** Through-zero-free classic flanger: 0.3-8 ms swept comb with bipolar feedback and stereo LFO offset. */
class FlangerEffect : public Effect
{
public:
    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const float* values, const FxContext& ctx) override;

private:
    double sr = 48000.0;
    bool primed = false;
    float phase = 0.0f;
    DelayLine line[2];
    DcBlock dc[2];
    Smooth rate, depth, fb, spread, mix;
};

/** 2-12 stage allpass phaser with exponential centre-frequency sweep, feedback and stereo offset. */
class PhaserEffect : public Effect
{
public:
    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const float* values, const FxContext& ctx) override;

private:
    static constexpr int kMaxStages = 12;
    double sr = 48000.0;
    bool primed = false;
    float phase = 0.0f;
    float state[2][kMaxStages] {};
    float fbState[2] {};
    Smooth rate, depth, freq, fb, spread, mix, stages;
};

/** 1-4 voice chorus with feedback and a lowpass in the wet path. */
class ChorusEffect : public Effect
{
public:
    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const float* values, const FxContext& ctx) override;

private:
    static constexpr int kMaxVoices = 4;
    double sr = 48000.0;
    bool primed = false;
    float phase[kMaxVoices] {};
    float fbState[2] {};
    DelayLine line[2];
    Biquad lpf;
    Smooth rate, depth, delay, fb, lpfHz, mix, weight[kMaxVoices];
};

} // namespace tessera::fx
