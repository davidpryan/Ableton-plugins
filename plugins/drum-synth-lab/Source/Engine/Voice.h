// One drum voice. Every model is synthesized from oscillators, noise and filters. Pure C++.
#pragma once
#include <cstdint>
#include "Params.h"

namespace dsl
{
// Sound settings captured when a hit starts.
struct VoiceSettings
{
    int model = M_KICK;
    float tune = 0;      // semitones
    float decayMs = 400;
    float punch = 0.5f;  // 0..1
    float sweepMs = 40;
    float tone = 0;      // -1..1
    float click = 0.3f;  // 0..1
    float noise = 0.2f;  // 0..1
    float drive = 0;     // 0..1
};

VoiceSettings settingsFromValues(const float* values, int slot);

// TPT state-variable filter.
struct Svf
{
    float g = 0, k = 1, a1 = 0, a2 = 0, a3 = 0, ic1 = 0, ic2 = 0;
    float lp = 0, bp = 0, hp = 0;
    void set(float fc, float q, float sr);
    void reset() { ic1 = ic2 = lp = bp = hp = 0; }
    void process(float x);
};

class Voice
{
public:
    void start(const VoiceSettings& s, float sampleRate, float velocity, float pitchRatio, float glideFromRatio, float glideMs);
    // Retune a sounding voice (legato glide) without restarting it.
    void glideTo(float pitchRatio, float glideMs);
    // Fade out over a few milliseconds (choke, retrigger, steal).
    void release();
    // Adds `n` samples to `out`. `bend` multiplies the pitch (pitch wheel).
    void render(float* out, int n, float bend = 1.0f);

    bool active() const { return isActive; }
    bool fading() const { return isFading; }
    int64_t age() const { return t; }
    float level() const { return amp; }
    float currentRatio() const { return ratio; }

private:
    float noiseSample();
    float renderSample(float bend);

    VoiceSettings set;
    float sr = 48000.f;
    bool isActive = false, isFading = false;
    int64_t t = 0;
    float vel = 1.f;

    // pitch
    float f0 = 50.f, ratio = 1.f, targetRatio = 1.f, glideCoef = 0.f;
    float pitchEnv = 1.f, pitchCoef = 0.f;

    // envelopes
    float amp = 1.f, ampCoef = 0.f, amp2 = 1.f, amp2Coef = 0.f;
    float attack = 0.f, attackInc = 1.f;
    float clickEnv = 1.f, clickCoef = 0.f;
    float noiseEnv = 1.f, noiseCoef = 0.f;
    float modEnv = 1.f, modCoef = 0.f;
    float fade = 1.f, fadeDec = 0.f;
    float tailEnv = 0.f, tailCoef = 0.f; // clap tail
    float burstEnv = 0.f, burstCoef = 0.f;
    int burstsLeft = 0;
    int64_t nextBurst = 0, burstGap = 1;

    // oscillators
    double ph[6] {};
    float hatHz[6] {};

    // filters
    Svf f1, f2, f3, f4;
    float lpState = 0.f, lpCoef = 1.f;
    float driveGain = 1.f, driveNorm = 1.f;
    uint32_t rng = 0x9e3779b9u;
};
} // namespace dsl
