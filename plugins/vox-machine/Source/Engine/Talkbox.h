#pragma once
// LPC "talkbox": the voice's spectral envelope (vocal tract) is estimated every few ms by linear
// prediction and imposed on a whitened carrier through an all-pole lattice filter. Reflection
// coefficients are interpolated per sample, which keeps the filter stable with no added latency.
// Also: the carrier whitener shared by every mode, and the fixed-vowel formant bank used by Choir.

#include "Dsp.h"
#include "Lpc.h"
#include <array>
#include <atomic>
#include <vector>

namespace vm::dsp
{
// Flattens any carrier (saw, chord, sidechained synth) to a unit-RMS, spectrally white signal
// that keeps its harmonics and pitch, so the vocal envelope alone shapes the tone.
class Whitener
{
public:
    static constexpr int kOrder = 10;
    void prepare (double sampleRate);
    void reset();
    void process (float* left, float* right, int numSamples); // in place

private:
    void analyse();
    double sr = 48000.0;
    int win = 1024, hop = 128, pos = 0, hopCount = 0;
    std::vector<float> ring, frame, window;
    std::array<float, kOrder + 1> aCur {}, aStep {};
    std::array<float, kOrder + 1> histL {}, histR {};
    float rmsL = 0, rmsR = 0, rmsAtk = 0, rmsRel = 0;
};

struct TalkboxSettings
{
    float formantSemis = 0;
    bool freeze = false;
};

class Talkbox
{
public:
    static constexpr int kMaxOrder = 48, kEnvPoints = 40;

    void prepare (double sampleRate);
    void reset();
    void setSettings (const TalkboxSettings& s) { settings = s; }

    // carrier must be whitened (unit RMS). Writes outL/outR.
    void process (const float* voice, const float* carL, const float* carR, float* outL, float* outR, int numSamples);

    int getOrder() const { return order; }
    float getEnvelope (int i) const { return envOut[(size_t) i].load (std::memory_order_relaxed); }
    static float envelopeHz (int i);
    float getGain() const { return gCur; }

private:
    void analyse();

    double sr = 48000.0;
    TalkboxSettings settings;
    int order = 24, win = 1536, hop = 192, ringSize = 8192, writePos = 0, hopCount = 0, envCountdown = 0;
    std::vector<float> ring, frame, window;
    std::array<double, kMaxOrder + 1> r {}, a {}, k {}, tmp {};
    std::array<float, kMaxOrder + 1> kCur {}, kStep {}, bL {}, bR {};
    std::array<float, kMaxOrder + 1> aForEnv {};
    float gCur = 0, gStep = 0, gTarget = 0;
    float preX = 0, deL = 0, deR = 0;
    std::array<std::atomic<float>, kEnvPoints> envOut {};
};

// Five-formant choir vowel filter (A E I O U, continuous morph) on a whitened carrier.
class VowelBank
{
public:
    void prepare (double sampleRate);
    void reset();
    void set (float vowel04, float formantSemis);
    void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples);

private:
    double sr = 48000.0;
    float lastVowel = -1, lastShift = -100;
    std::array<Biquad, 5> fl {}, fr {};
    std::array<float, 5> amp {};
};
} // namespace vm::dsp
