#pragma once
#include "dsp/fx/FxCommon.h"

namespace tessera::fx
{

/**
    Ten-mode distortion. Waveshaper modes run 4x oversampled (polyphase IIR); Downsample / Bit Crush run
    at the native rate. The effect always reports the same latency when enabled so mode changes never shift
    the signal; the rack calls processBypassed() while it is off to keep the overall latency constant.
*/
class DistortionEffect : public Effect
{
public:
    DistortionEffect();
    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const float* values, const FxContext& ctx) override;
    int getLatencySamples() const override { return latency; }

    /** Delay the signal by the effect latency without processing it (keeps the delay lines warm). */
    void processBypassed (juce::AudioBuffer<float>& buffer, int startSample, int numSamples);
    /** Clears everything except the latency-compensation delay (used when the effect is switched on). */
    void resetKeepDelay();

private:
    static constexpr int kChunk = 256;
    static float shape (int mode, float x) noexcept;
    void processChunk (float* L, float* R, int n, int mode, const float* v);

    double sr = 48000.0;
    int latency = 0;
    bool primed = false;
    int lastMode = -1;
    juce::dsp::Oversampling<float> os;
    DelayLine dryDelay[2], wetDelay[2];
    Biquad tone;
    DcBlock dc[2];
    Smooth drive, toneSm, bias, outGain, mix;
    float hold[2] {};
    float holdPhase = 0.0f;
    float gainArr[kChunk], biasArr[kChunk], driveArr[kChunk], compArr[kChunk];
    float dryBuf[2][kChunk];
};

} // namespace tessera::fx
