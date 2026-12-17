#pragma once
#include "Primitives.h"
#include "Fdn.h"
#include "Convolver.h"
#include "ClassicModes.h"
#include <memory>

namespace bloom
{
/** Impulse response + per-channel convolver state, built on a background thread, owned by the audio thread once published. */
struct ConvPack
{
    std::shared_ptr<const ConvIR> ir;
    ConvChannel ch[2];
    static std::shared_ptr<ConvPack> build (const std::vector<float>& L, const std::vector<float>& R)
    {
        auto p = std::make_shared<ConvPack>();
        p->ir = ConvIR::build (L, R);
        p->ch[0].prepare (p->ir.get()); p->ch[1].prepare (p->ir.get());
        return p;
    }
};

// Order is part of the saved state (the Mode choice parameter stores the index): only ever append.
enum Mode { Shimmer = 0, Vintage, Natural, Space, Convolution, Reverse,
            Plate, Room, Chamber, Spring, Gated, Digital80s, HugeSpace, AutoSwell, NumModes };

struct EngineParams
{
    int   mode = 0;
    float mix = 0.35f, decay = 4.0f, size = 0.6f, predelayMs = 20.0f, shim1 = 0.45f, bloom = 0.0f;
    bool  freeze = false, kill = false;
    float diffusion = 0.75f, modDepth = 0.4f, modRate = 0.3f, hiDampHz = 9000.0f, bassMult = 1.0f;
    float lowCutHz = 20.0f, highCutHz = 20000.0f, duck = 0.0f, width = 1.0f, outputDb = 0.0f;
    float pitch1 = 12.0f, pitch2 = 7.0f, shim2 = 0.0f, shimToneHz = 6000.0f;
    int   vintType = 0; float age = 0.0f;
    int   roomType = 0; float erLevel = 0.5f;
    float gravity = 0.0f;
    float swellMs = 1000.0f, swellShape = 0.5f;
    bool  swellSync = false; double swellQuarters = 4.0;   // length of a swell in quarter notes when synced
    double bpm = 120.0, ppq = -1.0; bool playing = false;  // host transport (ppq < 0 = unknown)
    // wave 2 classic modes
    float character = 0.5f;                                 // Plate brightness, Room walls, Chamber material, Huge Space spread
    int   springs = 2; float springTension = 0.5f, springDrip = 0.5f;
    int   gateShape = 0; float gateTimeMs = 350.0f, gateThreshDb = -30.0f;
    int   digiType = 0;
    float autoRiseMs = 600.0f, autoSensDb = -40.0f, autoDry = 1.0f;
};

class BloomEngine
{
public:
    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    /** Audio thread only. Passing a new pack fades the convolver out, swaps, and fades back in. */
    void setConvolution (std::shared_ptr<ConvPack> p) { pendingConv = std::move (p); }
    std::shared_ptr<ConvPack> takeRetired() { return std::move (retired); }
    bool wantsConvolutionPack() const { return curConv == nullptr; }

    /** in/out may alias. sc may be null (use input for ducking). */
    void process (const float* inL, const float* inR, const float* scL, const float* scR,
                  float* outL, float* outR, int n, const EngineParams& p);

    float getOutPeak() const { return outPeak; }
    float getInPeak() const { return inPeak; }

private:
    // ----- per-mode state -----
    struct ShimmerState
    {
        Fdn fdn; Allpass diff[2][4]; PitchShifter sh[2][2]; OnePole tone[2];
        float injL = 0, injR = 0;
    } shim;
    struct VintageState
    {
        Allpass inAp[4]; OnePole bw; DelayLine d1[2], d2[2]; ModAllpass ap1[2], ap2[2];
        OnePole damp[2]; float feedL = 0, feedR = 0, phase = 0, curScale = 1, tgtScale = 1;
        float gHalf = 0.9f, dd1 = 0.7f, dd2 = 0.5f, modS = 0, modInc = 0, quant = 32768.f, drive = 1.f;
        float holdL = 0, holdR = 0; int holdCount = 0, holdN = 1;
    } vint;
    struct NaturalState
    {
        Fdn fdn; DelayLine er; DelayLine lateIn; Allpass diff[2][3];
        struct Tap { float ms, gl, gr; };
        std::vector<Tap> taps[4];
        float curScale = 1, tgtScale = 1, erLevel = 0.5f, lateGain = 1.0f;
    } nat;
    struct SpaceState
    {
        Fdn fdn; Allpass diff[2][4]; float tailAge = 0;
    } space;
    struct ReverseState
    {
        std::vector<float> bufA[2], bufB[2];
        float *cap[2] {}, *play[2] {};
        int idx = 0, segLen = 48000, playLen = 0, maxLen = 0;
        float lastL = 0, lastR = 0;
        Fdn fdn; Allpass diff[2][2];
    } rev;
    float convGain = 0, convTarget = 1;
    ClassicModes classic;

    // ----- helpers -----
    void configureMode (int m, const EngineParams& p, int n);
    void resetMode (int m);
    void tickMode (int m, float l, float r, float& oL, float& oR);
    float sizeScale (float size) const { return 0.4f * std::pow (6.25f, size); }

    // ----- shared state -----
    double sr = 48000; int maxBlock = 512;
    DelayLine pd[2];
    EnvFollower inEnv, duckEnv, scEnv;
    Smoother sMix, sOut, sWidth, sDuck, sPre, sFreezeIn, sKill, sKillOut, sSwell, sXfade;
    OnePole lc[2][2], hc[2][2];
    float inPeak = 0, outPeak = 0;
    int curMode = 0, prevMode = -1; float xfade = 1.0f;
    int quietSamples = 0; float swellPos = 0;
    float curBloomSec = 0;
    // current block's mode-level params (set in configureMode)
    EngineParams cp;
    float modeFreezeScale = 1;
    std::shared_ptr<ConvPack> curConv, pendingConv, retired;
    bool needSnap = true;
    float shimTarget1 = 0, shimTarget2 = 0;
};
} // namespace bloom
