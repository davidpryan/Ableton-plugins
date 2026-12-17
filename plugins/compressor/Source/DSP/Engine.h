#pragma once
// JUCE-free dynamics engine: transient shaper -> compressor -> multiband -> clipper (stereo).
#include "Dsp.h"
#include "../Params.h"

namespace cmp
{
struct Meters
{
    float inPk[2] {}, outPk[2] {};   // linear peaks since the last take
    float compGr = 0;                // dB of reduction (positive)
    float tsGain = 0;                // dB, signed, largest magnitude
    float clipRed = 0;               // dB of clipping (positive)
    float scPk = 0;                  // linear peak of the sidechain feeding the compressor
    float bandGr[8] {};              // dB signed (negative = reduction), largest magnitude
    float bandLvl[8] {};             // dB band level (peak)
};

class Engine
{
public:
    static constexpr int kMaxBlock = 512;

    void prepare (double sampleRate);
    void reset();
    void setParams (const float* values);                       // kNumParams floats
    /** In place, stereo. sc may be null (no external sidechain); scR may be null for a mono sidechain. */
    void process (float* l, float* r, int n, const float* scL, const float* scR);
    int  latencySamples() const;
    Meters takeMeters();

    /** Static gain computer (dB in, dB gain reduction out, <= 0). Shared with the editor's curve display. */
    static float gainComputer (float levelDb, float thr, float ratio, float knee) noexcept;
    /** Clipper transfer function, input normalised to the ceiling (1.0 = ceiling), output likewise. */
    static float clipCurve (int shape, float softness01, float v) noexcept;
    static void  busValues (const float* p, float& ratio, float& attackMs, float& releaseMs, bool& autoRel) noexcept;

private:
    struct Chunk { float *l, *r; int n; const float *scl, *scr; };
    void processChunk (Chunk c);
    void derive();
    void runTransient (float* x[2], int n, const float* sc[2]);
    void runComp (float* x[2], int n, const float* sc[2]);
    void runMultiband (float* x[2], int n, const float* sc[2]);
    void runClipper (float* x[2], int n);

    double sr = 48000;
    float P[kNumParams] {};
    Meters meters_;

    // I/O
    float inGPrev = 1, outGPrev = 1, mixPrev = 1, bypassPrev = 0;
    dsp::Delay dryDelay[2];
    float dry[2][kMaxBlock] {};
    float scBuf[2][kMaxBlock] {};
    float scMs[2][kMaxBlock] {};
    int   latencyNow = 0;

    // transient
    float tsFast = 0, tsSlow = 0, tsG = 0;
    // compressor
    dsp::Delay laDelay[2];
    dsp::Biquad scHp[2], scLp[2];
    float rms2[2] {}, grDb[2] {}, gLin[2] { 1, 1 }, grMem = 0, thrS = -18, ratioS = 4, mkS = 0, scLevelMk = 0;
    dsp::DcBlock compDc[2];
    uint32_t rng = 12345;
    float satHold = 0;
    // multiband
    dsp::Crossover xo, xoSc;
    float bandRms[8] {}, bandG[8] {};
    // clipper
    dsp::Oversampler os;
    dsp::Delay ckDry[2];
    dsp::DcBlock ckDc[2];
    float ckScratch[2][kMaxBlock] {};
    float cDrive = 1, cCeil = 1, cKnee = 0.5f; int cShape = 1;
    float ckMaxIn = 0, ckMaxOut = 0;
    // smoothed (per chunk ramps / one-pole) values so automation does not zipper
    float compMixS = 1, trOutPrev = 1, ckMixPrev = 1, ckInvPrev = 1, ckCeilPrev = 1;
    bool smPrimed = false;   // first chunk after reset jumps straight to the targets
    // derived
    int laSamples = 0;
};
} // namespace cmp
