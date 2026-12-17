// Processing modules: resonance suppressor, auto EQ, parametric EQ, multiband dynamics + imager.
#pragma once
#include <atomic>
#include "Dsp.h"
#include "Params.h"

namespace mma
{
// Envelope follower with separate attack and release (one-pole).
struct Envelope
{
    float att = 0, rel = 0, z = 0;
    void set(double attackS, double releaseS, double fs)
    {
        att = (float) std::exp(-1.0 / std::max(1.0, attackS * fs));
        rel = (float) std::exp(-1.0 / std::max(1.0, releaseS * fs));
    }
    inline float process(float x) { const float a = x > z ? att : rel; z = x + a * (z - x); return z; }
    void reset() { z = 0; }
};

// ---------------------------------------------------------------------------------------------
// Dynamic resonance suppressor. STFT (sqrt-Hann, 75 % overlap); each bin is compared with a smoothed
// spectral envelope and pulled down when it sticks out. Latency = frame size (fixed per sample rate).
struct ResonanceParams
{
    bool on = false;
    float depth = 0.4f, sharpness = 0.5f, selectivity = 0.5f, attackMs = 10, releaseMs = 120, loHz = 200, hiHz = 16000;
    int mode = RES_Stereo;
    bool delta = false;
    float mix = 1;
};

class ResonanceSuppressor
{
public:
    static constexpr int kDisplayBins = 96;
    static int frameSizeFor(double fs);
    void prepare(double fs);
    void reset();
    int latency() const { return N; }
    void process(float* l, float* r, int n, const ResonanceParams& p);
    // reduction in dB (<= 0) at kDisplayBins log-spaced points from 20 Hz to 20 kHz
    std::atomic<float> display[kDisplayBins];
    float averageReductionDb() const { return avgGr.load(); }

    // The per-frame gain computation, exposed for tests: power spectrum in, reduction (dB, <= 0) out.
    static void computeTargetReduction(const float* powerDb, int numBins, double binHz, const ResonanceParams& p,
                                       float* outDb, std::vector<double>& scratch);

private:
    void processFrame(const ResonanceParams& p);
    double fs = 48000;
    int N = 1024, hop = 256, bins = 513;
    Fft fft;
    std::vector<float> win;
    std::vector<float> hist[2], acc[2], dryDelay[2];
    int hpos = 0, apos = 0, cnt = 0, dpos = 0, warm = 0;
    std::vector<std::complex<float>> X[2];
    std::vector<float> pw, target, state[2], det[2];
    std::vector<double> scratch;
    float mixState = 0;
    bool wasActive = false;
    std::atomic<float> avgGr { 0 };
};

// ---------------------------------------------------------------------------------------------
// Perceptual-style auto EQ: a bank of half-octave bands follows the programme and nudges every band
// toward a smooth balance line fitted to the programme itself (recover dips, tame bumps), with a bias
// that tilts the line and a brighten control for the top end.
struct AutoEqParams
{
    bool on = false;
    float recover = 0.3f, tame = 0.3f, bias = 0, brighten = 0, loHz = 40, hiHz = 16000, speedS = 1;
};

class AutoEq
{
public:
    static constexpr int kBands = 19; // 31.5 Hz .. 16 kHz, half-octave spacing
    static double bandHz(int i) { return 31.5 * std::pow(2.0, i * 0.5); }
    void prepare(double fs);
    void reset();
    void process(float* l, float* r, int n, const AutoEqParams& p);
    std::atomic<float> gainDb[kBands];
    std::atomic<float> levelDb[kBands];

    // The gain rule, exposed for tests: band levels in, gains out.
    static void computeGains(const float* levels, const AutoEqParams& p, float* gains);

private:
    double fs = 48000;
    Biquad analysis[kBands];
    float ms[kBands] {}, smoothedGain[kBands] {};
    Biquad filt[2][kBands];
    float appliedGain[kBands] {};
    int counter = 0;
    float active = 0;
};

// ---------------------------------------------------------------------------------------------
struct EqParams
{
    bool on = true;
    float hpHz = 10, lpHz = 22000;
    float freq[kEqBands] { 90, 220, 600, 1800, 4500, 10000 }, gain[kEqBands] {}, q[kEqBands] { 0.7f, 0.9f, 0.9f, 0.9f, 0.9f, 0.7f };
};

class ParamEq
{
public:
    void prepare(double fs);
    void reset();
    void process(float* l, float* r, int n, const EqParams& p);
    // magnitude response in dB of the current settings (for the display and tests)
    static double responseDb(const EqParams& p, double hz, double fs);
    static void design(const EqParams& p, int band, double fs, Biquad& out);

private:
    double fs = 48000;
    EqParams cur;                       // smoothed (gliding) band settings
    bool first = true, hpOn = false, lpOn = false, bandOn[kEqBands] {};
    float lastHp = -1, lastLp = -1;
    Biquad bands[2][kEqBands], hp[2][2], lp[2][2];
};

// ---------------------------------------------------------------------------------------------
struct MultibandParams
{
    bool mbOn = false, imgOn = false;
    float xover[3] { 120, 1000, 6000 };
    float attackMs = 15, releaseMs = 150, mix = 1;
    float thresh[kMbBands] { -18, -18, -18, -18 }, ratio[kMbBands] { 2, 2, 2, 2 }, gainDb[kMbBands] {}, width[kMbBands] { 1, 1, 1, 1 };
};

class MultibandImager
{
public:
    void prepare(double fs);
    void reset();
    void process(float* l, float* r, int n, const MultibandParams& p);
    std::atomic<float> grDb[kMbBands];
    static float staticCurveDb(float levelDb, float threshDb, float ratio); // gain change in dB (<= 0)

private:
    double fs = 48000;
    Crossover xl, xr;
    float lastX[3] { -1, -1, -1 };
    Envelope env[kMbBands];
    float grBlock[kMbBands] {};
    float lastAtt = -1, lastRel = -1;
    float sMakeup[kMbBands] {}, sWidth[kMbBands] {}, sMix = 1; bool smPrimed = false;   // smoothed band gain / width / mix
    float mixG = 0;
};
} // namespace mma
