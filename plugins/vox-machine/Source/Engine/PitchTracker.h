// Shared with Ghost Voice (plugins/ghost-voice/Source/dsp), namespace renamed to vm::dsp.
#pragma once
// Monophonic pitch tracker: YIN cumulative-mean-normalised difference computed with an FFT,
// plus pYIN-style candidate selection (keeps continuity with the previous estimate to avoid
// octave jumps) and hysteresis on the voicing decision.

#include <complex>
#include <vector>
#include "Fft.h"

namespace vm::dsp
{
class PitchTracker
{
public:
    struct Result
    {
        float period = 0.0f;   // in samples, valid when voiced
        bool  voiced = false;
        float clarity = 0.0f;  // 0..1 (1 - cmndf at the chosen lag)
        float rms = 0.0f;
    };

    // minHzGlobal sets the analysis window; ranges can later be narrowed with setRange.
    void prepare (double sampleRate, float minHzGlobal, float maxHzGlobal);
    void reset();

    void setRange (float minHz, float maxHz);
    void setSensitivity (float s01);   // higher = more things count as voiced

    // Number of input samples analyze() expects (oldest first).
    int getFrameLength() const { return frameLen; }

    Result analyze (const float* frame);

private:
    double sr = 48000.0;
    int frameLen = 0, win = 0, maxLag = 0;
    int tauMin = 2, tauMax = 100;
    float yinThreshold = 0.15f, voicedThreshold = 0.35f, gate = 0.0005f;

    Fft fft;
    std::vector<std::complex<float>> bufA, bufB;
    std::vector<float> cmndf, prefixEnergy;

    float prevPeriod = 0.0f;
    bool  prevVoiced = false;
    float history[3] = { 0, 0, 0 };
    int   historyCount = 0;
};
} // namespace vm::dsp
