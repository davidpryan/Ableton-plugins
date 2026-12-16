// What the assistant listens for: tonal balance, loudness, dynamics, stereo width and a few features
// used to recognise the kind of track. Works live (Learn) or offline on a reference file.
#pragma once
#include "Dsp.h"
#include "Meters.h"

namespace mma
{
constexpr int kThirdOctBands = 31; // 20 Hz .. 20 kHz
inline double thirdOctHz(int i) { return 20.0 * std::pow(2.0, i / 3.0); }
// stereo/dynamics bands used by the multiband section and the imager
inline int widthBandFor(double hz, const float* xover) { return hz < xover[0] ? 0 : hz < xover[1] ? 1 : hz < xover[2] ? 2 : 3; }

struct LearnStats
{
    bool valid = false;
    double seconds = 0;
    float bandDb[kThirdOctBands] {};   // energy per third octave, dB (relative scale)
    float lufs = -70, truePeakDb = -120, lra = 0, plr = 0;
    float width[4] {};                 // side/mid amplitude ratio in the four multiband bands
    float bandRmsDb[4] { -120, -120, -120, -120 }; // RMS level of each multiband band, dBFS
    float centroidHz = 1000;
    float onsetsPerSec = 0;
    float peakiness = 0;               // average height of narrow spectral peaks (resonances), dB
    float lowMonoCorrelation = 1;      // correlation below 120 Hz
};

class Analyzer
{
public:
    static constexpr int kOrder = 12, kN = 1 << kOrder, kHop = kN / 2;
    Analyzer() { fft.init(kOrder); }
    void prepare(double fs);
    void start();
    void push(const float* l, const float* r, int n);
    LearnStats finish() const;
    double seconds() const { return (double) samples / fs; }

private:
    void frame();
    double fs = 48000;
    Fft fft;
    std::vector<float> win, bufL, bufR;
    std::vector<std::complex<float>> xl, xr;
    std::vector<double> power, prevMag;
    int fill = 0;
    long long samples = 0;
    int frames = 0;
    double sideE[4] {}, midE[4] {}, bandMs[4] {}, centroidNum = 0, centroidDen = 0, peakSum = 0;
    double fluxMean = 0;
    int onsets = 0, sinceOnset = 0;
    double lowLL = 0, lowRR = 0, lowLR = 0;
    Biquad lowL, lowR;
    lm::LoudnessMeter loud;
    float xover[3] { 120, 1000, 6000 };
    std::vector<float> scratchDb, scratchOut;
    std::vector<double> scratchSc;
};

// Offline analysis of a whole file (used for reference tracks).
LearnStats analyseBuffer(const float* l, const float* r, int n, double fs);
} // namespace mma
