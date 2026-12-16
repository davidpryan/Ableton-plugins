// Effects chain: Distortion > Phaser > Chorus/Ensemble > EQ > Delay > Reverb > Compressor > Limiter
#pragma once
#include "Dsp.h"
#include "Params.h"

namespace va
{
class FxChain
{
public:
    void prepare(double sampleRate);
    void reset();
    void setTempo(double bpm) { tempo = (float) std::max(20.0, bpm); }
    // p = the full flat parameter array. In-place stereo processing.
    void process(float* L, float* R, int n, const float* p);
    float gainReduction() const { return grDb; }

private:
    struct DelayLine
    {
        std::vector<float> b; int w = 0;
        void init(int n) { b.assign((size_t) n, 0.f); w = 0; }
        void clear() { std::fill(b.begin(), b.end(), 0.f); w = 0; }
        void push(float x) { b[(size_t) w] = x; if (++w >= (int) b.size()) w = 0; }
        float read(float d) const
        {
            const int N = (int) b.size();
            float r = (float) w - d;
            while (r < 0.f) r += (float) N;
            const int i0 = (int) r; const float f = r - (float) i0;
            return b[(size_t) i0 % (size_t) N] * (1.f - f) + b[(size_t) (i0 + 1) % (size_t) N] * f;
        }
    };

    void distortion(float* L, float* R, int n, const float* p);
    void phaser(float* L, float* R, int n, const float* p);
    void chorus(float* L, float* R, int n, const float* p);
    void eq(float* L, float* R, int n, const float* p);
    void delay(float* L, float* R, int n, const float* p);
    void reverb(float* L, float* R, int n, const float* p);
    void compressor(float* L, float* R, int n, const float* p);

    float sr = 44100.f, tempo = 120.f, grDb = 0.f;

    // distortion
    OnePole distTone[2]; float dcX[2] = { 0, 0 }, dcY[2] = { 0, 0 }; float crushHold[2] = { 0, 0 }; int crushCnt[2] = { 0, 0 };
    // phaser
    float phLfo = 0.f; float phAp[2][8] = {}; float phFb[2] = { 0, 0 };
    // chorus
    DelayLine chD[2]; float chLfo = 0.f; float flFb[2] = { 0, 0 };
    // eq
    Biquad eqLow[1], eqMid[1], eqHigh[1];
    float eqLastLow = 1e9f, eqLastMid = 1e9f, eqLastHigh = 1e9f, eqLastF = 0.f;
    // delay
    DelayLine dlL, dlR; float dlTimeL = 0.f, dlTimeR = 0.f; OnePole dlLp[2]; float dlHpState[2] = { 0, 0 }, dlHpIn[2] = { 0, 0 };
    // reverb
    static constexpr int kLines = 8;
    DelayLine rvLine[kLines]; float rvLen[kLines]; OnePole rvDamp[kLines]; float rvLfoPh = 0.f;
    DelayLine rvPre[2]; DelayLine rvAp[4]; float rvApLen[4] = { 142.f, 107.f, 379.f, 277.f };
    // compressor
    float cpEnv = 0.f;
};
} // namespace va
