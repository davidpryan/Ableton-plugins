// Physical Strings engine: modal models (music box comb, kalimba tine, marimba bar) and
// plucked-string waveguides (harp, tanpura with jawari bridge), plus a tanpura-style
// drone player. Pure C++ (no JUCE), so the tests can drive it.
#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include "Dsp.h"
#include "ModalBank.h"
#include "Params.h"

namespace ps
{
struct EngineParams
{
    int model = M_MusicBox;
    float hardness = 0.5f, position = 0.25f, noise = 0.3f, velSens = 0.7f;
    float releaseSec = kReleaseRingMs / 1000.0f; bool ring = true;
    int polyphony = 32;
    float decay = 1.0f, damping = 0.4f, character = 0.3f, body = 0.5f, tuneCents = 0, drift = 0;
    bool drone = false; float droneCycleSec = 3.5f; int droneTuning = 0;
    float reverb = 0.25f, roomSize = 0.45f, width = 1.0f, spread = 0.4f, tone = 0, levelDb = 0;

    static EngineParams fromValues(const float* v);
};

constexpr int kMaxVoices = 48;
constexpr int kNumDroneStrings = 4;

class Voice
{
public:
    void prepare(double sampleRate);
    bool isActive() const { return active; }

    struct Start
    {
        int model = 0, note = 60; float freq = 261.6f, velocity = 0.8f, gain = 1.0f;
        float hardness = 0.5f, position = 0.25f, decay = 1, damping = 0.4f, character = 0.3f, noise = 0.3f;
        float pan = 0; uint32_t seed = 1;
    };
    void start(const Start& s);    // fresh resonator
    void restrike(const Start& s); // excite the already-ringing resonator again
    void damp(float releaseSeconds);
    void kill(float seconds = 0.008f);
    void stop() { active = false; }
    // Adds into l and r.
    void render(float* l, float* r, int n, float pitch);
    float level() const { return peak; }

    int note = -1, model = 0, droneString = -1;
    uint64_t age = 0;
    bool keyDown = false, sustained = false, damped = false, killing = false;

private:
    void setupExcitation(const Start& s);
    void setupModal(const Start& s);
    void setupString(const Start& s);
    float excitation();
    float renderModalSample(float x);
    float lastNoise = 0;
    float renderStringSample(float x, float readDelay);
    void updateStringTuning(float pitch);

    double sr = 48000;
    bool active = false;
    float gl = 0.7f, gr = 0.7f, outGain = 1;
    float env = 1, envMul = 1;
    float peak = 0; int quietBlocks = 0; int ageSamples = 0;

    // excitation: half-sine contact pulse (plus its pluck-position comb for strings) and a noise burst
    int pulseLen = 32, pulsePos = 1 << 30, combLag = 0; float pulseAmp = 0, combGain = 0;
    Noise noise; Biquad noiseBp; float noiseEnv = 0, noiseMul = 0.99f, noiseExcite = 0, noiseDirect = 0;

    // modal models
    ModalBank bank;
    int fundMode = -1;
    Biquad buzzBp; float buzz = 0, buzzEnv = 0;

    // waveguide strings
    std::vector<float> line; int linePos = 0, lineMask = 0;
    float freq = 261.6f, loopA = 0.2f, loopG = 0.999f, out1 = 0, lpZ = 0, apA = 0;
    std::array<float, 4> apX {}, apY {};          // stiffness (dispersion) allpasses
    float jawEnv = 0, jawRel = 0.999f, jawAvg = 0; std::array<float, 4> jawS {}; // jawari bridge
    float baseDelay = 100, readDelay = 100, lastPitch = 1.0f;
    float jawari = 0, pdTotal = 0, period = 100;
    DcBlock dc;
};

class StringsEngine
{
public:
    StringsEngine();
    void prepare(double sampleRate, int maxBlock);
    void reset();
    void setParams(const EngineParams& p);
    const EngineParams& getParams() const { return params; }

    void noteOn(int note, float velocity01);
    void noteOff(int note);
    void controller(int cc, int value);
    void pitchBend(int value14);  // 0..16383, centre 8192, +-2 semitones
    void allNotesOff();

    // Renders into l and r (cleared first).
    void process(float* l, float* r, int n);

    int activeVoices() const;
    bool sustainDown() const { return sustain; }
    bool droneRunning() const { return droneOn; }
    int droneRoot() const { return droneRootNote; }
    float noteFrequency(int note) const;
    // Per-note ringing level (max over voices), for the editor's resonator view.
    void noteLevels(float* out128) const;

private:
    Voice::Start makeStart(int note, float vel, float detuneCents, float panOverride, bool usePan);
    void playNote(int note, float vel, int droneString, float detuneCents = 0);
    Voice* allocVoice();
    void releaseVoice(Voice& v);
    void updateDrone();
    void droneTick();
    void stopDrone();
    void updateBus();
    float pitchFactor();

    EngineParams params;
    double sr = 48000;
    int maxBlock = 512;
    std::array<Voice, kMaxVoices> voices;
    uint64_t ageCounter = 0;
    uint32_t seedCounter = 1;
    bool sustain = false;
    std::array<bool, 128> held {};
    std::array<float, 128> heldVel {};
    float bend = 0; // semitones

    // drone
    bool droneOn = false, droneLatched = false;
    int droneRootNote = -1, droneStep = 0; float droneVel = 0.7f;
    double droneTimer = 0;
    Noise droneRnd;

    // drift: slow wobble of the whole instrument's pitch (music-box motor, tape)
    double driftPhase = 0; float driftTarget = 0, driftValue = 0; int driftCount = 0;
    Noise driftRnd;

    // bus
    int busModel = -1; float busBody = -1, busTone = 1e9f, busRoom = -1;
    Biquad hpL, hpR, pk1L, pk1R, pk2L, pk2R, lowL, lowR, highL, highR;
    DcBlock dcL, dcR;
    Smoothed reverbMix, outGain, widthAmt;
    Room room;
    std::vector<float> busL, busR;
};
} // namespace ps
