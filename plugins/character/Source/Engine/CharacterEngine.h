// Character: analog-style saturation, single band or up to four bands. Pure C++ engine.
#pragma once
#include <atomic>
#include "ColourStage.h"
#include "Dsp.h"
#include "Params.h"
#include "analog/Hysteresis.h"

namespace ch
{
enum Curve { C_Tanh, C_Knee, C_BiasTanh, C_Pentode, C_Cubic, C_Diode, C_Fuzz, C_Rectify, C_Fold, C_Crush, C_Smooth,
             C_Hyst, C_Triode, C_Inflate, C_Germanium, C_Muff, C_Octave, C_Destroy };

struct StyleDef
{
    const char* name;
    int curve;
    float bias;       // DC offset into the curve (even harmonics)
    float hfEmphDb;   // treble pushed into the curve, then removed after it
    float hfEmphHz;
    float lfEmphDb;   // bass pushed into the curve, then removed after it
    float lfEmphHz;
    float postLpHz;   // gentle treble roll-off after the curve, 0 = off
    float sag;        // level-dependent bias shift and gain sag (tubes)
    float driveScale;
    float makeupDb;
};

const StyleDef& styleDef(int style);

// Memoryless transfer curve, normalised to unity slope at the origin. amount (0..1) is used by Crush.
float shapeCurve(int curve, float x, float bias, float amount);

// What the UI draws: input level (linear) -> output for a band's current settings (no filters, no sag).
float transferPreview(int style, float driveDb, float x);

struct EngineParams
{
    int numBands = 1;
    float xover[3] { 200, 1500, 6000 };
    float inputDb = 0, outputDb = 0, mix = 1;
    bool punish = false, autoGain = false;
    float lowCutHz = 10, thump = 0, highCutHz = 22000;
    int qualityLog2 = 2;
    float lfoRateHz = 1; int lfoSync = 0, lfoShape = 0;
    struct Band
    {
        int style = S_Tape;
        float driveDb = 6, tone = 0, feedback = 0, dynamics = 0, lfo = 0, mix = 1, levelDb = 0;
        int stereo = 0; bool mute = false, solo = false;
    } band[kMaxBands];
    ColourParams colour;

    static EngineParams fromValues(const float* v); // v indexed like paramDefs()
};

struct Transport { bool valid = false, playing = false; double bpm = 120, ppq = 0; };

class CharacterEngine
{
public:
    CharacterEngine();
    void prepare(double sampleRate, int maxBlock);
    void reset();
    void setParams(const EngineParams& p) { next = p; }
    void setTransport(const Transport& t) { transport = t; }
    // process stereo in place (pass the same pointer twice for mono)
    void process(float* left, float* right, int numSamples);

    int getLatency() const { return Oversampler::latencyFor(activeQuality) + colour.latency(); }
    static int latencyForQuality(int q) { return Oversampler::latencyFor(q); }

    // metering (read from any thread)
    std::atomic<float> inPeak { 0 }, outPeak { 0 }, autoGainDb { 0 };
    std::atomic<float> bandDriveDb[kMaxBands];
    std::atomic<float> bandLevel[kMaxBands];
    std::atomic<float> lfoValue { 0 };
    std::atomic<float> colourLevel { 0 };   // how much the colour unit is changing the signal (peak)

    // the per-band tape style's hysteresis settings and its small-signal gain
    static const analog::HysteresisParams& tapeStyleHysteresis();
    static float tapeStyleInvGain();

private:
    struct ChanState
    {
        OnePole hfPre, hfPost, lfPre, lfPost, postLp, toneLp;
        Biquad fbBp;
        analog::Hysteresis hyst;
        float sagEnv = 0, fbY = 0, holdPhase = 1, holdVal = 0;
        void reset() { hfPre.reset(); hfPost.reset(); lfPre.reset(); lfPost.reset(); postLp.reset(); toneLp.reset(); fbBp.reset(); hyst.reset(); sagEnv = 0; fbY = 0; holdPhase = 1; holdVal = 0; }
    };
    struct BandState
    {
        ChanState ch[2];
        float env = 0;
        float sDrive = 6, sTone = 0, sFb = 0, sMix = 1, sLevel = 1;
        float levelAcc = 0;
    };

    void configureFilters();
    void configureStyles();
    void applyQuality(int q);
    float lfoTick();
    inline float processBandSample(int b, ChanState& st, float x, float gain, float fb, float tiltLo, float tiltHi, float mix, float amount);

    double fs = 44100, osFs = 176400;
    int maxBlock = 512;
    EngineParams cur, next;
    Transport transport;
    int activeQuality = 2, factor = 4;
    Oversampler os[2];
    Crossover xo[2];
    Biquad lowCut[2], highCut[2];
    OnePole dcBlock[2];
    ColourStage colour;
    analog::FracDelay dryDelay[2];
    BandState bands[kMaxBands];
    float sXover[3] { 200, 1500, 6000 };
    int configuredBands = 0;
    int styleCache[kMaxBands] { -1, -1, -1, -1 };
    float bandCentre[kMaxBands] { 100, 500, 2000, 8000 };
    float configuredX[3] { 0, 0, 0 };
    float configuredLow = -1, configuredThump = -1, configuredHigh = -1;
    bool lowOn = false, highOn = false;

    // smoothed globals
    float sIn = 1, sOut = 1, sMix = 1;
    // auto gain
    double agIn = 0, agOut = 0; float agGain = 1; double agCoef = 0.999, agSmooth = 0.999;
    double envAtt = 0.9, envRel = 0.99, sagAtt = 0.9, sagRel = 0.99;
    float smoothCoef = 0.99f;
    // lfo
    double lfoPhase = 0; float lfoRand = 0, lfoRandTarget = 0, lfoOut = 0; Rng rng;
    float peakInAcc = 0, peakOutAcc = 0;
    int meterCounter = 0;
    int xoverCounter = 0;
};
} // namespace ch
