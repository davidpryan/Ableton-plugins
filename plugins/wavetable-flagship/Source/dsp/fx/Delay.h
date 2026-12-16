#pragma once
#include "dsp/fx/FxCommon.h"
#include <atomic>

namespace tessera::fx
{

/** Stereo / ping-pong / mono delay with tempo sync, filtered saturating feedback and tape-style wobble. */
class DelayEffect : public Effect
{
public:
    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const float* values, const FxContext& ctx) override;
    double getTailSeconds() const override { return tail.load(); }

private:
    static constexpr float kMaxSeconds = 4.0f;
    double sr = 48000.0;
    bool primed = false;
    DelayLine line[2];
    float hpState[2] {}, lpState[2] {};
    float wobblePhase[3] {};
    Smooth timeL, timeR, fb, wobble, mix, lowHz, highHz;
    std::atomic<double> tail { 4.0 };
};

} // namespace tessera::fx
