#pragma once
#include "dsp/fx/FxCommon.h"
#include <atomic>

namespace tessera::fx
{

/**
    Single-band feed-forward compressor, or a 3-band "OTT-style" multiband that compresses downward above
    and upward below the threshold in every band. Gain reduction (dB, positive) is available via
    getGainReductionDb() after each process() call.
*/
class CompressorEffect : public Effect
{
public:
    void prepare (double sampleRate, int maxBlockSize) override;
    void reset() override;
    void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const float* values, const FxContext& ctx) override;
    float getGainReductionDb() const noexcept { return grDb.load(); }

private:
    static constexpr int kBands = 3;
    void processSingle (float* L, float* R, int n, const float* v);
    void processMulti (float* L, float* R, int n, const float* v);

    double sr = 48000.0;
    bool primed = false;
    int lastMode = -1;
    std::atomic<float> grDb { 0.0f };

    // single band
    float rmsSq = 0.0f, grState = 0.0f;
    // multiband
    juce::dsp::LinkwitzRileyFilter<float> xover1, xover2, xover2b;
    float bandMs[kBands] {}, bandGain[kBands] {};

    Smooth makeup, mix, depth;
};

} // namespace tessera::fx
