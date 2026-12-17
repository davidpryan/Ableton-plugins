#pragma once
#include "EngineTypes.h"
#include "LinearPhase.h"
#include "SpectralStage.h"
#include <atomic>
#include <condition_variable>
#include <mutex>
#include <thread>
#include <memory>

namespace prism
{
// 2x half-band oversampler (95 taps Kaiser) for the "natural phase" path. Latency 47 samples at the base rate.
class HalfbandOs
{
public:
    static constexpr int T = 95, C = 47;
    static constexpr int latency = C;
    void prepare (int maxBlock);
    void reset();
    void up (int ch, const float* in, int n, double* out2n);
    void down (int ch, const double* in2n, int n, float* out);
private:
    float h[T];
    std::vector<float> xh[2];          // input history for the upsampler (base rate)
    std::vector<double> vh[2];         // history for the downsampler (2x rate)
    std::vector<double> work;
    std::vector<float> upBuf;
};

class EqEngine
{
public:
    EqEngine();
    ~EqEngine();

    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void setParams (const EngineParams& p);
    int getLatency() const { return latencyNow; }
    // L/R in place; scL/scR optional (external sidechain, same length) or nullptr
    void process (float* L, float* R, int n, const float* scL, const float* scR);

    // Deterministic kernel building on the audio thread (for tests / offline use).
    void setSynchronousKernels (bool s) { syncKernels = s; }

    // UI read-outs
    float getSlotGainDb (int slot) const { return dynGainUi[slot].load (std::memory_order_relaxed); }
    float getSlotDetectorDb (int slot) const { return detUi[slot].load (std::memory_order_relaxed); }
    float getPitchHz() const { return w2.getPitchHz(); }
    float getPitchActivity() const { return w2.getPitchActivity(); }
    float getAutoGainDb() const { return autoGainUi.load (std::memory_order_relaxed); }
    float getSpacerGr (int b) const { return stage.spacerGr[b].load (std::memory_order_relaxed); }
    const EngineParams& getParams() const { return P; }

private:
    static constexpr int kChunk = 32;
    struct SlotRt
    {
        bool init = false;
        double sf = 1000, sg = 0, sq = 1;
        SectionList list;
        Biquad bq[kMaxSections];
        int ns = 0;
        double z[2][kMaxSections][2] {};
        // detector
        Biquad det; double dz[2][2] {};
        double detF = -1, detQ = -1;
        float env = 0.f, avgDb = -60.f;
        bool wasActive = false;
        float lastDesignGain = 1e9f;
        double lastF = -1, lastQ = -1;
        int lastKey = -1;
    };

    void rebuildLatency();
    void designSlot (SlotRt& s, const BandParams& bp, double gainDb, double fsCore);
    void runDynamics (int start, int len, const float* inL, const float* inR, const float* scL, const float* scR);
    void processIir (float* L, float* R, int n, const float* scL, const float* scR);
    void processLinear (float* L, float* R, int n, const float* scL, const float* scR);
    void workerLoop();
    void submitKernelJob();
    void computeAutoGain();
    double slotStaticGain (int slot) const;
    BandParams slotParams (int slot) const;

    double fs = 48000.0;
    int maxBlock = 512;
    EngineParams P;
    bool havePrepared = false;
    int latencyNow = 0;
    int activePhase = -1;
    bool stageActive = false;
    int fadeIn = 0;

    SlotRt slots[kSlots];
    float effGain[kSlots] {};     // effective gain (dB) incl. dynamics + scale, per slot (current chunk)
    float lastSubmitGain[kSlots] {};
    BandParams lastSubmitSlot[kSlots];
    int sinceSubmit = 0;
    bool submittedOnce = false;

    HalfbandOs os;
    bool useOs = false;
    std::vector<double> osL, osR, tmpD1, tmpD2;
    std::vector<float> inCopyL, inCopyR, scrL, scrR;

    // linear path
    MsConvolver conv;
    KernelDesigner designer;
    KernelSet kernelSet;
    std::thread worker;
    std::mutex jobMutex;
    std::condition_variable jobCv;
    KernelJob pendingJob;
    bool jobPending = false, quit = false, syncKernels = false;
    KernelJob syncJob;
    FftT<float> workerFft;
    std::vector<std::complex<float>> workerTmp;
    int convTaps = 0;

    SpectralStage stage;
    Wave2Stage w2;
    std::vector<float> delayBuf[2];
    int delayPos = 0;

    float outGainLin = 1.f, autoGainDb = 0.f, autoGainSmoothed = 0.f, bypassMix = 0.f;
    std::atomic<float> dynGainUi[kSlots], detUi[kSlots];
    std::atomic<float> autoGainUi { 0.f };
};
} // namespace prism
