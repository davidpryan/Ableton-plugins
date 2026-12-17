#pragma once
#include "Primitives.h"
#include "Fdn.h"

// Wave 2 "classic" reverb engines: Plate, Room, Chamber, Spring, Gated, 80s Digital, Huge Space, Auto-Swell.
// Each engine keeps its own state so modes can crossfade. No JUCE dependency (built into the DSP test too).
namespace bloom
{
struct EngineParams;

// RBJ biquad, transposed direct form II
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void clear() { z1 = z2 = 0; }
    inline float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void setLP (float fc, float q, double sr) { design (0, fc, q, 0, sr); }
    void setHP (float fc, float q, double sr) { design (1, fc, q, 0, sr); }
    void setPeak (float fc, float q, float db, double sr) { design (2, fc, q, db, sr); }
private:
    void design (int type, float fc, float q, float db, double sr)
    {
        const float w = kTwoPi * clampf (fc, 10.0f, (float) sr * 0.45f) / (float) sr;
        const float cw = std::cos (w), sw = std::sin (w), al = sw / (2.0f * std::max (0.05f, q));
        float B0, B1, B2, A0, A1, A2;
        if (type == 0)      { B0 = (1 - cw) * 0.5f; B1 = 1 - cw; B2 = B0; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; }
        else if (type == 1) { B0 = (1 + cw) * 0.5f; B1 = -(1 + cw); B2 = B0; A0 = 1 + al; A1 = -2 * cw; A2 = 1 - al; }
        else
        {
            const float A = std::pow (10.0f, db / 40.0f);
            B0 = 1 + al * A; B1 = -2 * cw; B2 = 1 - al * A; A0 = 1 + al / A; A1 = -2 * cw; A2 = 1 - al / A;
        }
        b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
    }
};

/** Figure-eight allpass/delay tank (Dattorro topology) with true stereo injection, a two-band
    decay (separate low and high gains so Bass Mult never pushes the loop above unity) and
    modulated allpasses. Lengths are in ms so it can run at any rate, including decimated rates. */
struct Tank
{
    void prepare (double fs, float maxScale);
    void clear();
    void set (float scale, float rt60, bool infinite, float dampHz, float bassMult, float diffusion,
              float modDepthMs, float modRateHz, float killGain);
    void snapScale() { scale = tgtScale; }
    void tick (float inL, float inR, float extraModL, float extraModR, float& oL, float& oR);

    double fs = 48000;
    ModAllpass ap1[2], ap2[2];
    DelayLine d1[2], d2[2];
    OnePole damp[2], lo[2];
    float feed[2] {}, scale = 1, tgtScale = 1, gHi = 0.5f, gLo = 0.5f, modS = 0, modInc = 0, phase = 0, scaleCoef = 1e-4f;
};

class ClassicModes
{
public:
    void prepare (double sampleRate);
    void reset (int mode);
    /** Block-rate parameter update. killGain is the smoothed Kill (1 = normal, 0 = killed). */
    void configure (int mode, const EngineParams& p, int n, float killGain, float inputEnv);
    void tick (int mode, float l, float r, float& oL, float& oR);
    /** Auto-Swell volume envelope (0..1) for this input sample; call once per sample while Auto-Swell is audible. */
    float swellGain (float l, float r);
    void snap (const EngineParams& p);

private:
    double sr = 48000;

    struct PlateEng
    {
        Allpass inAp[2][4]; Biquad bw[2], hp[2]; Tank tank;
    } plate;

    struct RoomEng
    {
        static constexpr int kTaps = 24;
        DelayLine er; Allpass diff[2][3]; Fdn fdn; OnePole wall[2];
        float tgtL[kTaps] {}, tgtR[kTaps] {}, curL[kTaps] {}, curR[kTaps] {}, gL[kTaps] {}, gR[kTaps] {};
        float erLevel = 0.5f; bool fresh = true;
    } room;

    struct ChamberEng
    {
        Biquad spkHp[2], spkPk[2], spkLp[2]; Allpass diff[2][6]; Fdn fdn; DelayLine er;
        float erLevel = 0.5f, erScale = 1.0f;
    } chamber;

    struct SpringLine
    {
        static constexpr int kStages = 40, kMaxK = 32;
        float xb[kStages][kMaxK] {}, yb[kStages][kMaxK] {};
        int idx = 0, K = 6;
        DelayLine loop; Biquad lp; float fb = 0, g = 0.5f, lenS = 1000, a = 0.6f, phase = 0;
        void clear();
        inline float disperse (float x)
        {
            const float aa = a;
            for (int s = 0; s < kStages; ++s)
            {
                const float xk = xb[s][idx], yk = yb[s][idx];
                const float y = aa * x + xk - aa * yk;
                xb[s][idx] = x; yb[s][idx] = flushDenormal (y);
                x = y;
            }
            if (++idx >= K) idx = 0;
            return x;
        }
    };
    struct SpringEng
    {
        SpringLine s[3]; Biquad inHp[2], dripHp[2], outHp[2];
        int count = 2; float drip = 0.5f, modS = 0, modInc = 0, outGain = 1;
    } spring;

    struct GatedEng
    {
        Allpass diff[2][4]; Fdn fdn; EnvFollower env; Smoother gs;
        int shape = 0, hold = 0, gateN = 16000, sinceTrig = 1 << 29; float thr = 0.03f; bool above = false, frozen = false;
    } gated;

    struct DigitalEng
    {
        int D = 2, ph = 0; double fsLow = 24000;
        Biquad aaIn[2][2], aaOut[2][2]; Allpass inAp[2][3]; Tank tank;
        float prevL = 0, prevR = 0, curL = 0, curR = 0, quant = 32768.0f;
        float rnd[2] {}, rndStep[2] {}, modMs = 0; int rndCount = 0; Rng rng { 0xBEEF1u };
    } digi;

    struct HugeEng
    {
        Allpass diff[2][6]; Fdn a, b; float tailAge = 0, spread = 0.5f;
    } huge;

    struct SwellEng
    {
        Allpass diff[2][4]; Fdn fdn;
        EnvFollower fast, slow; float pos = 1.0e9f, riseN = 24000, thr = 0.01f; int quiet = 1 << 29; bool above = false;
    } swell;

    void roomTargets (float size, float character);
};
} // namespace bloom
