// Mix and Master Assistant engine. Pure C++ (no JUCE) so the tests build fast.
//
// in -> input gain -> [Learn analyser] -> resonance suppressor -> auto EQ -> EQ
//    -> multiband dynamics + imager -> true-peak limiter (+ dither) -> output gain -> meters
#pragma once
#include <atomic>
#include "Analysis.h"
#include "Limiter.h"
#include "Meters.h"
#include "Modules.h"

namespace mma
{
struct EngineParams
{
    float inputDb = 0, outputDb = 0;
    ResonanceParams res;
    AutoEqParams aeq;
    EqParams eq;
    MultibandParams mb;
    lm::LimParams lim;

    static EngineParams fromValues(const float* v); // v indexed like paramDefs()
};

class MasterEngine
{
public:
    enum LearnState { L_Idle, L_StartRequested, L_Running, L_StopRequested, L_Done };

    void prepare(double sampleRate, int maxBlock);
    void reset();
    void setParams(const EngineParams& p) { params = p; }
    void process(float* l, float* r, int n); // r may equal l (mono)
    int getLatency() const { return res.latency() + lim.latency(); }
    double getSampleRate() const { return fs; }

    // Learn (message thread): start, stop, then read the result once learnState() == L_Done
    void startLearning() { learn.store(L_StartRequested); }
    void stopLearning() { int s = L_Running; if (!learn.compare_exchange_strong(s, L_StopRequested)) { s = L_StartRequested; learn.compare_exchange_strong(s, L_Idle); } }
    int learnState() const { return learn.load(); }
    double learnSeconds() const { return learnSecs.load(); }
    const LearnStats& learnedStats() const { return learned; } // valid when learnState() == L_Done
    void acknowledgeLearned() { int s = L_Done; learn.compare_exchange_strong(s, L_Idle); }

    // meters
    lm::LoudnessMeter& outputMeter() { return outLoud; }
    lm::LoudnessMeter& inputMeter() { return inLoud; }
    std::atomic<float> outMomentary { -120 }, outShort { -120 }, outIntegrated { -120 }, outTruePeak { -120 }, outRange { 0 };
    std::atomic<float> inShort { -120 }, inIntegrated { -120 };
    std::atomic<float> limiterGr { 0 }, correlation { 1 };
    std::atomic<bool> resetMetersRequested { false };

    ResonanceSuppressor res;
    AutoEq aeq;
    MultibandImager mb;

private:
    double fs = 48000;
    int maxBlock = 512;
    EngineParams params;
    ParamEq eq;
    lm::LimiterChain lim;
    lm::LoudnessMeter outLoud, inLoud;
    Analyzer analyzer;
    LearnStats learned;
    std::atomic<int> learn { L_Idle };
    std::atomic<double> learnSecs { 0 };
    std::vector<float> right;
    float inG = 1, outG = 1;
    double corrLR = 0, corrLL = 0, corrRR = 0;
};
} // namespace mma
