// Style Coach analysis core (JUCE-free so it can be unit tested on its own).
//
// One Analyzer measures a stereo stream the way the coaching views need it:
//   - loudness per ITU-R BS.1770-4 / EBU R128: momentary, short-term, integrated (gated) and loudness range
//   - true peak (4x oversampled) and sample peak, PLR (peak to loudness ratio), crest factor
//   - long-term average spectrum in 31 third-octave bands (20 Hz to 20 kHz) and 4 broad bands,
//     normalised to their own average level (see normaliseDb), so curves compare regardless of loudness
//   - stereo width (side share of energy) in low / mid / high bands, overall and low-band correlation
//   - clip events and DC offset
//
// Two views of the same stream are kept: "long-term" (everything since reset()) and "recent"
// (roughly the last 10 seconds), picked when you take a snapshot.
#pragma once
#include "Dsp.h"
#include <array>
#include <deque>

namespace sc
{
constexpr int kNumBands = 31;
constexpr int kNumBroad = 4;
constexpr int kNumWidthBands = 3;
constexpr double kSilenceDb = -120.0;

/** Nominal (ISO) centre frequencies used for labels. */
inline const char* bandLabel (int i)
{
    static const char* labels[kNumBands] = { "20", "25", "31", "40", "50", "63", "80", "100", "125", "160", "200", "250",
        "315", "400", "500", "630", "800", "1k", "1.25k", "1.6k", "2k", "2.5k", "3.15k", "4k", "5k", "6.3k", "8k", "10k",
        "12.5k", "16k", "20k" };
    return labels[std::clamp (i, 0, kNumBands - 1)];
}
inline double bandCentreHz (int i) { return 1000.0 * std::pow (2.0, (i - 17) / 3.0); }
inline const char* broadName (int i)
{
    static const char* n[kNumBroad] = { "Low", "Low-mid", "High-mid", "High" };
    return n[std::clamp (i, 0, kNumBroad - 1)];
}
inline const char* widthBandName (int i)
{
    static const char* n[kNumWidthBands] = { "Low", "Mid", "High" };
    return n[std::clamp (i, 0, kNumWidthBands - 1)];
}
/** First third-octave band index of each broad band (the last one runs to band 30). */
constexpr int kBroadStart[kNumBroad + 1] = { 0, 9, 17, 25, kNumBands };
constexpr double kWidthSplitLowHz = 150.0, kWidthSplitHighHz = 4000.0;

/** Spectrum curves are normalised so the average (in dB) of the bands from 40 Hz to 16 kHz is 0 dB.
    A log-domain average is used (rather than share of total power) so that the dominant low end
    doesn't swamp the comparison: a 6 dB bass excess shows up as roughly +6 dB in the low bands. */
constexpr int kNormFirst = 3, kNormLast = 29;
constexpr double kBandFloor = -40.0;

inline void normaliseDb (std::array<double, kNumBands>& db)
{
    double mean = 0;
    for (int b = kNormFirst; b <= kNormLast; ++b) mean += db[(size_t) b];
    mean /= (double) (kNormLast - kNormFirst + 1);
    for (auto& v : db) v = std::max (kBandFloor, v - mean);
}

inline std::array<double, kNumBroad> broadFromBands (const std::array<double, kNumBands>& db)
{
    std::array<double, kNumBroad> out {};
    for (int g = 0; g < kNumBroad; ++g)
    {
        const int first = std::max (kBroadStart[g], kNormFirst), last = std::min (kBroadStart[g + 1] - 1, kNormLast);
        double m = 0;
        for (int b = first; b <= last; ++b) m += db[(size_t) b];
        out[(size_t) g] = m / (double) (last - first + 1);
    }
    return out;
}

struct Snapshot
{
    bool valid = false;            // enough audio (3 s) to say anything
    double seconds = 0;            // audio analysed for this view

    double momentary = kSilenceDb, shortTerm = kSilenceDb, integrated = kSilenceDb; // LUFS
    double maxShortTerm = kSilenceDb;
    double lra = 0;                // LU
    double truePeak = kSilenceDb;  // dBTP
    double samplePeak = kSilenceDb;// dBFS
    double plr = 0;                // true peak - integrated (dB), "punch" / dynamics
    double crest = 0;              // sample peak - RMS (dB)
    double rms = kSilenceDb;       // dBFS, unweighted

    std::array<double, kNumBands> bands {};   // dB, normalised (see normaliseDb)
    std::array<double, kNumBroad> broad {};   // average dB of each broad band's third-octave bands
    std::array<double, kNumWidthBands> width {}; // % side energy (0 = mono, 50 = uncorrelated, 100 = out of phase)
    double widthAll = 0;
    double correlation = 1, lowCorrelation = 1;
    double clipsPerMinute = 0;
    double dcOffset = 0;           // linear
};

class Analyzer
{
public:
    Analyzer();
    void prepare (double sampleRate);
    void reset();
    /** R may be nullptr for mono input. */
    void process (const float* L, const float* R, int n);
    Snapshot snapshot (bool recent) const;

    double getSampleRate() const noexcept { return fs; }
    double secondsAnalysed() const noexcept { return (double) totalFrames / fs; }

    /** Skips the true-peak oversampler (used for fast offline region analysis). */
    void setTruePeakEnabled (bool b) noexcept { tpEnabled = b; }

private:
    struct LoudnessHist
    {
        static constexpr int kBins = 1000;          // 0.1 LU bins from -70 to +30 LUFS
        std::array<double, kBins> count {}, power {};
        void clear() { count.fill (0); power.fill (0); }
        void add (double meanSquare);
        double integrated (double relGate) const;   // gated loudness (LUFS)
        double range() const;                        // EBU LRA from short-term values
    };

    void processSample (double l, double r);
    void endSubBlock();
    void runFft();
    static double gatedIntegrated (const std::deque<double>& blocks);
    static double rangeFrom (const std::deque<double>& st);

    double fs = 48000;
    bool tpEnabled = true;
    long long totalFrames = 0;

    // K-weighting
    Biquad kPre[2], kRlb[2];
    // 100 ms sub-blocks
    int subLen = 4800, subPos = 0;
    double subSum = 0;
    std::deque<double> subBlocks;                    // last 30 sub-block mean squares (summed over channels)
    LoudnessHist histInt, histSt;
    std::deque<double> recentBlocks, recentSt;       // 400 ms block mean squares (last 10 s), short-term (last 60 s)
    double momentary = kSilenceDb, shortTerm = kSilenceDb, maxSt = kSilenceDb, maxStRecent = kSilenceDb;
    std::deque<double> recentStMax;

    // peaks
    std::vector<double> tpTaps;                      // 4 phases x 12 taps
    std::array<std::array<double, 12>, 2> tpHist {};
    int tpPos = 0;
    double tpMax = 0, spMax = 0, tpBlock = 0, spBlock = 0;
    std::deque<double> recentTp, recentSp;           // per sub-block maxima, last 10 s
    long long nearFullRun[2] {};

    // Per sub-block accumulators, folded into the long-term sums and the ~10 s moving averages.
    struct Acc
    {
        double sq = 0, dc = 0, clips = 0, frames = 0;
        std::array<double, kNumWidthBands> eM {}, eS {};
        double LL = 0, RR = 0, LR = 0, lLL = 0, lRR = 0, lLR = 0;
        void clear() { *this = Acc(); }
        void addScaled (const Acc& o, double k)
        {
            sq += o.sq * k; dc += o.dc * k; clips += o.clips * k; frames += o.frames * k;
            for (int i = 0; i < kNumWidthBands; ++i) { eM[(size_t) i] += o.eM[(size_t) i] * k; eS[(size_t) i] += o.eS[(size_t) i] * k; }
            LL += o.LL * k; RR += o.RR * k; LR += o.LR * k; lLL += o.lLL * k; lRR += o.lRR * k; lLR += o.lLR * k;
        }
        void scale (double k) { Acc z; z.addScaled (*this, k); *this = z; }
    };
    Acc block, total, recent;
    double recentAlphaBlock = 0.01;

    // spectrum
    Fft fft;
    int fftSize = 16384, fftPos = 0, hop = 8192;
    std::vector<double> fftIn, window;
    std::vector<std::complex<double>> fftBuf;
    std::vector<int> binBand;                        // band index per bin or -1
    std::array<double, kNumBands> bandSum {}, bandRecent {};
    double recentAlphaFrame = 0.1;

    // stereo band split (Linkwitz-Riley 4th order = two Butterworth sections)
    Biquad lowL[2], lowR[2], highL[2], highR[2];
};
}
