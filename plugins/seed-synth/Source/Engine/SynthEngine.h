// Seed Synth: the sound engine. 8-voice polyphonic, two morphing oscillators with FM,
// sub, coloured noise, wavefolder, drive, multimode SVF, three envelopes, LFO and a
// chorus / ping-pong delay / FDN reverb chain. Everything is driven by a Genome.
// Plain C++ (no JUCE) so the tests and the sound matcher can run it offline.
#pragma once
#include "Genome.h"
#include <vector>

namespace seed
{
class SynthEngine
{
public:
    static constexpr int kMaxVoices = 8;

    void prepare(double sampleRate, int maxBlockSize);
    void reset();

    void setPatch(const Genome& g, bool tonal) { patch = g; tonalMode = tonal; }
    void setVolumeDb(float db) { volumeDb = db; }
    void setVelocitySensitivity(float s) { velSens = clamp01(s); }
    void setFxEnabled(bool on) { fxOn = on; }

    void noteOn(int note, float velocity01);
    void noteOff(int note);
    void allNotesOff(bool hard);
    void setSustain(bool down);
    void setPitchBend(float semis) { bendSemis = semis; }
    void setModWheel(float v01) { modWheel = clamp01(v01); }

    // Adds nothing: writes (overwrites) n samples into L and R.
    void render(float* left, float* right, int numSamples);

    int activeVoices() const;
    double getSampleRate() const { return sr; }

private:
    struct Derived
    {
        float w1 = 0, w2 = 0, lvl2 = 0, fm = 0, sub = 0, noise = 0, noiseA = 0, noiseGain = 1, fold = 0;
        float semi1 = 0, semi2 = 0, detune = 0, pitchEnv = 0, pitchCoef = 0, vibrato = 0;
        float ftype = 0, cutoff = 1000, res = 0, k = 2, drive = 1, driveComp = 1, keyTrack = 0, filterEnv = 0;
        float atkInc = 1, decCoef = 0, sustain = 1, relCoef = 0, modAtkInc = 1, modDecCoef = 0, fmEnv = 0;
        float lfoInc = 0, lfoShape = 0, lfoFilter = 0, lfoAmp = 0, lfoFm = 0, spread = 0, mixGain = 1;
        float chorus = 0, delayMix = 0, delaySamples = 1000, delayFb = 0, reverbMix = 0, reverbSize = 0.5f;
    };

    struct Voice
    {
        bool active = false, held = false, sustained = false;
        int note = 60;
        float vel = 1.0f;
        uint32_t age = 0;
        double p1 = 0, p2 = 0, psub = 0;
        float noiseLp = 0;
        float ic1[2] { 0, 0 }, ic2[2] { 0, 0 };
        int envStage = 0; // 0 attack, 1 decay/sustain, 2 release
        float env = 0;
        int modStage = 0;
        float modEnv = 0;
        float pitchEnvLevel = 1;
        float g = 0.1f, cutSmooth = -1;
    };

    void computeDerived();
    void renderVoice(Voice& v, float* L, float* R, int n, const float* lfo);
    void processFx(float* L, float* R, int n);
    float noise();

    Genome patch = defaultGenome();
    bool tonalMode = true, fxOn = true;
    float volumeDb = -6.0f, velSens = 0.6f, bendSemis = 0, modWheel = 0;
    bool sustainDown = false;
    double sr = 48000.0;
    int maxBlock = 512;
    Derived d;
    Voice voices[kMaxVoices];
    uint32_t ageCounter = 0;
    uint32_t noiseState = 22222;

    // LFO (shared by all voices)
    double lfoPhase = 0;
    float lfoHold = 0, lfoHoldTarget = 0, lfoSmooth = 0;
    std::vector<float> lfoBuf, mixL, mixR;

    // FX state
    std::vector<float> chorusBuf[2];
    int chorusPos = 0;
    double chorusPhase[2] { 0, 0.37 };
    std::vector<float> delayBuf[2];
    int delayPos = 0;
    float delayTimeSmooth = -1, delayLp[2] { 0, 0 };
    static constexpr int kFdn = 8;
    std::vector<float> fdnBuf[kFdn];
    int fdnPos[kFdn] {};
    float fdnLp[kFdn] {};
    std::vector<float> apBuf[4];
    int apPos[4] {};
    float dcX[2] { 0, 0 }, dcY[2] { 0, 0 };
    float gainSmooth = 0;
};

// Offline render of one note as mono, used by sound matching and the tests.
void renderNote(SynthEngine& engine, const Genome& g, bool tonal, float midiNote, int totalSamples,
                int holdSamples, std::vector<float>& outMono);
} // namespace seed
