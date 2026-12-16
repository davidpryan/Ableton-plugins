#pragma once
#include "dsp/fx/FxCommon.h"

namespace tessera::fx
{

/** Unison-style thickener: up to 8 LFO-modulated delay voices plus a "dimension" width stage. */
class HyperEffect : public Effect
{
public:
    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const float* values, const FxContext& ctx) override;

private:
    static constexpr int kMaxVoices = 8;
    double sr = 48000.0;
    bool primed = false;
    DelayLine line[2], dimLine[2];
    Allpass dimAp[2];
    float phase[kMaxVoices] {};
    float panL[kMaxVoices] {}, panR[kMaxVoices] {}, rateMul[kMaxVoices] {}, baseMs[kMaxVoices] {};
    Smooth rate, detune, dim, mix, weight[kMaxVoices];
};

} // namespace tessera::fx
