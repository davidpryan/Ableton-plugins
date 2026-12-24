#pragma once
// Channel vocoder: 8-40 log-spaced bands. Each band is a 4th-order band-pass (two cascaded
// biquads) on the voice, an attack/release envelope follower, and matching band-passes on the
// stereo carrier, optionally shifted in frequency (formant shift).

#include "Dsp.h"
#include <array>
#include <atomic>

namespace vm::dsp
{
struct VocoderSettings
{
    int bands = 20;
    float formantSemis = 0;
    float envAttackMs = 4, envReleaseMs = 40;
    float emphasis = 0.5f;   // 0..1 high-band tilt
    float bandWidth = 0.5f;  // 0 narrow .. 1 wide
    bool freeze = false;
};

class Vocoder
{
public:
    static constexpr int kMaxBands = 40;

    void prepare (double sampleRate);
    void reset();
    void setSettings (const VocoderSettings& s);

    // carrier must already be level-normalised; output is written (not added).
    void process (const float* voice, const float* carL, const float* carR, float* outL, float* outR, int numSamples);

    int getNumBands() const { return numBands; }
    float getBandHz (int b) const { return bandHz[(size_t) b]; }
    float getBandEnvelope (int b) const { return envOut[(size_t) b].load (std::memory_order_relaxed); }

private:
    void design();

    double sr = 48000.0;
    VocoderSettings settings;
    int numBands = 20;
    bool needsDesign = true;

    struct Band
    {
        Biquad mod1, mod2, cl1, cl2, cr1, cr2;
        float env = 0, gain = 1;
    };
    std::array<Band, kMaxBands> band {};
    std::array<float, kMaxBands> bandHz {};
    std::array<std::atomic<float>, kMaxBands> envOut {};
    float atkCoef = 0, relCoef = 0, makeup = 1;
};
} // namespace vm::dsp
