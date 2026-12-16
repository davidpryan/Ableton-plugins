// Room Upright engine: modelled upright and felt piano, tine and reed electric pianos,
// clavi, and a player for user multisamples. Pure C++ (no JUCE), so the tests can drive it.
#pragma once
#include <array>
#include <atomic>
#include <cstdint>
#include <vector>
#include "Dsp.h"
#include "Params.h"
#include "SampleSet.h"

namespace ru
{
struct EngineParams
{
    int model = M_Upright;
    float felt = 0, hammer = 0.5f, dynamics = 0.6f, velCurve = 0, decay = 1, release = 0.25f;
    float mechanics = 0.35f, pedalNoise = 0.3f, resonance = 0.3f, tuneCents = 0, stretch = 0.5f, detune = 0.25f;
    float mic = 0.3f, roomSize = 0.4f, width = 1, tone = 0, drive = 0;
    float tremRate = 4.5f, tremDepth = 0; int tremMode = 1;
    float phaser = 0, levelDb = 0; int polyphony = 32;

    static EngineParams fromValues(const float* v);
};

constexpr int kMaxVoices = 64;
constexpr int kMaxOsc = 112;

class Voice
{
public:
    void prepare(double sampleRate);
    bool isActive() const { return active; }

    struct Start
    {
        int model, note; float velocity, gain, freq;
        float hammer, felt, decay, detune, softPedal;
        const SampleSet* samples; int zone; bool releaseSample;
        uint32_t seed;
    };
    void start(const Start& s);
    void damp(float releaseSeconds);   // key up with no pedal holding it
    void kill(float seconds = 0.008f); // fast fade (re-strike, voice steal, all-notes-off)
    void render(float* l, float* r, int n, const SampleSet* samples);
    float level() const;               // rough current amplitude, for stealing

    int note = -1, model = 0;
    uint64_t age = 0;
    bool keyDown = false, sustained = false, sostenuto = false, damped = false, killing = false, releaseVoice = false;
    float velocity = 0;

private:
    void startAdditive(const Start& s);
    void startClavi(const Start& s);
    void addOsc(double freq, double amp, double t60, double phase = 0.0);
    void renderAdditive(float* out, int n);
    void renderClavi(float* out, int n);
    void renderSample(float* out, int n, const SampleSet* samples);
    void cull();

    double sr = 48000;
    bool active = false;
    float gl = 0.7f, gr = 0.7f, outGain = 1;
    float env = 1, envMul = 1; // multiplicative fade used by kill()
    int envCount = 0;
    int attackPos = 0, attackLen = 0;

    // additive bank: [0, numA) goes through the pickup nonlinearity (electric pianos)
    alignas(32) float re[kMaxOsc], im[kMaxOsc], cr[kMaxOsc], ci[kMaxOsc], w[kMaxOsc];
    int numOsc = 0, numA = 0;
    float drive = 1, c2 = 0, c3 = 0, bias = 0, nlNorm = 1;
    DcBlock dc;

    // clavi waveguide
    std::vector<float> line; int linePos = 0, lineMask = 0;
    float loopDelay = 100, apCoef = 0, apZ = 0, apX1 = 0, lpB = 0.2f, lpZ = 0, loopGain = 0.999f, targetLoopGain = 0.999f;
    int pickup = 10; float freqHz = 100;

    // sample playback
    int zone = -1; double pos = 0, inc = 1;
    float sampleEnv = 1, sampleRelMul = 1;
    bool sampleReleasing = false;

    std::vector<float> scratch;
};

// Short filtered-noise events: hammer thumps, damper thuds, pedal swoosh.
struct NoiseBurst
{
    bool active = false;
    Biquad bp;
    Noise noise;
    float env = 0, decayMul = 0.99f, gain = 0, gl = 0.7f, gr = 0.7f;
};

class KeysEngine
{
public:
    KeysEngine();
    ~KeysEngine();
    void prepare(double sampleRate, int maxBlock);
    void reset();
    void setParams(const EngineParams& p);
    const EngineParams& getParams() const { return params; }

    void noteOn(int note, float velocity01);
    void noteOff(int note);
    void controller(int cc, int value);
    void allNotesOff();

    // Adds the instrument into l and r (cleared first).
    void process(float* l, float* r, int n);

    // User samples. Message thread: offer a new set (engine takes ownership; returns false if
    // one is still waiting to be picked up). collectGarbage() frees a set the audio thread retired.
    bool offerSampleSet(SampleSet* set);
    void collectGarbage();
    const SampleSet* currentSampleSet() const { return samples; }
    bool hasSamples() const { return samples != nullptr && !samples->empty(); }

    int activeVoices() const;
    bool sustainDown() const { return sustain; }
    float noteFrequency(int note) const;
    float velocityGain(float v) const;
    float curvedVelocity(float v) const;

private:
    void startVoice(int note, float vel, bool releaseSample);
    Voice* allocVoice();
    void burst(float freq, float q, float decaySeconds, float gain, int note);
    void triggerKeyNoise(int note, float vel, bool on);
    void updateBusFilters();
    void releaseVoice(Voice& v);

    EngineParams params;
    double sr = 48000;
    int maxBlock = 512;
    std::array<Voice, kMaxVoices> voices;
    std::array<NoiseBurst, 24> bursts;
    uint64_t ageCounter = 0;
    uint32_t seedCounter = 1;
    bool sustain = false, sostenutoPedal = false;
    float softPedal = 0;
    int busModel = -1; float busFelt = -1;

    // bus processing
    std::array<Biquad, 4> bodyL, bodyR;
    Biquad feltL, feltR, lowL, lowR, highL, highR, roomLpL, roomLpR;
    float lastTone = 1e9f;
    std::array<Biquad, 24> reson;
    std::array<float, 24> resonFreq {};
    Smoothed resonGain, closeGain, roomGain, driveAmt, tremDepth, phaserMix, outGain, widthAmt;
    AdaaTanh shaperL, shaperR;
    Phaser phaser;
    Room room;
    double tremPhase = 0;
    float lastRoomSize = -1, lastTuneForReson = 1e9f;

    std::vector<float> busL, busR;

    SampleSet* samples = nullptr;
    std::atomic<SampleSet*> pendingSamples { nullptr };
    std::atomic<SampleSet*> retiredSamples { nullptr };
};
} // namespace ru
