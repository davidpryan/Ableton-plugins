// One drum hit: a modal synthesis voice (membrane or cymbal modes, exciter, wires/wash noise)
// or, when the user has loaded a sample for that drum, a sample player. Pure C++.
#pragma once
#include <memory>
#include <vector>
#include "Dsp.h"
#include "Params.h"

namespace lrd
{
// A user sample: mono, at its own sample rate.
struct SampleData
{
    std::vector<float> data;
    double sampleRate = 44100.0;
    std::string name;
};

// Per-drum sound settings, worked out from the parameters once per block.
struct DrumShape
{
    float tuneRatio = 1;  // 2^(semitones/12)
    float decay = 1;      // T60 multiplier
    float tone = 0;       // -1 .. 1 (soft/dark .. hard/bright)
    float chr = 0.5f;     // 0 .. 1 (beater, wires, attack, sizzle or wash)
    float hatOpen = -1;   // CC4 openness 0..1 for closed-hat notes, -1 = not used
};

class DrumVoice
{
public:
    static constexpr int kMaxModes = 40;

    void prepare(float sampleRate) { sr = sampleRate; active = false; }
    void start(int art, float velocity, const DrumShape& shape, uint32_t seed, const SampleData* sample);
    void choke(float seconds);       // fast fade (hi-hat foot, cymbal grab)
    void render(float* out, int n);  // adds into out
    bool isActive() const { return active; }
    int articulation() const { return art; }
    float loudness() const { return active ? lastPeak * chokeGain : 0.0f; }
    int ageSamples() const { return age; }

private:
    void setupKick(const DrumShape&);
    void setupSnare(const DrumShape&);
    void setupTom(const DrumShape&, float baseHz, float baseT60);
    void setupHat(const DrumShape&);
    void setupCymbal(const DrumShape&);
    void addMode(float freq, float t60, float amp);
    void updateGlide();
    float exciterSample();

    float sr = 44100;
    bool active = false;
    int art = 0;
    int age = 0;
    float vel = 1, amp = 1;
    Rng rng;

    // modes
    Resonator modes[kMaxModes];
    float modeFreq[kMaxModes] {}, modeGain[kMaxModes] {};
    int numModes = 0;
    float glide = 0, glideCoef = 0, glideEnv = 0; // membrane tension pitch drop
    int glideCounter = 0;

    // exciter: half-sine mallet pulse plus a noise burst
    int malletLen = 1, malletPos = 0;
    float malletAmp = 0;
    float burstEnv = 0, burstCoef = 0, burstAmp = 0;
    OnePoleLP burstLP;

    // kick body oscillator (pitch-swept sine)
    bool hasBody = false;
    double bodyPhase = 0;
    float bodyFreq = 50, bodyBend = 0, bodyBendCoef = 0, bodyBendEnv = 0;
    float bodyEnv = 0, bodyCoef = 0, bodyAmp = 0, bodyAttack = 0, bodyAttackInc = 1;

    // noise layer (snare wires, cymbal wash, beater click)
    Svf noiseFilt;
    float noiseEnv = 0, noiseCoef = 0, noiseAmp = 0, noiseAttack = 1, noiseAttackInc = 1;
    float noiseBp = 1, noiseHp = 0, noiseLp = 0;
    bool noiseFollowsHead = false;
    float headFollow = 0;

    // second noise layer (short click / crack / chick)
    Svf clickFilt;
    float clickEnv = 0, clickCoef = 0, clickAmp = 0;

    float outGain = 1;
    bool saturate = false;

    // choke
    float chokeGain = 1, chokeCoef = 1;
    bool choking = false;

    // sample playback
    const SampleData* sample = nullptr;
    double samplePos = 0, sampleInc = 1;
    OnePoleLP sampleLP;
    float sampleEnv = 1, sampleEnvCoef = 1;
    int sampleHold = 0;

    // silence detection
    float lastPeak = 1;
    int quietBlocks = 0;
};
} // namespace lrd
