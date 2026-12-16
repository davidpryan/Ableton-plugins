#pragma once
// Spectrum analyzer core: lock-free sample FIFOs filled from the audio thread, FFT + smoothing on a
// worker thread (see PluginProcessor). Also accumulates the long-term spectrum used by Learn / Match.
#include "EngineTypes.h"
#include "Fft.h"
#include <array>
#include <atomic>
#include <vector>

namespace prism
{
constexpr int kLearnBands = 60;                           // 1/6 octave bands, 20 Hz .. 20 kHz
inline double learnEdge (int i) { return 20.0 * std::pow (1000.0, i / (double) kLearnBands); }
inline double learnCenter (int i) { return 20.0 * std::pow (1000.0, (i + 0.5) / kLearnBands); }

class SampleFifo
{
public:
    void init (size_t n = 1u << 16) { buf.assign (n, 0.f); mask = n - 1; w.store (0); }
    void push (const float* l, const float* r, int n)
    {
        size_t wp = w.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i) buf[(wp + (size_t) i) & mask] = r ? 0.5f * (l[i] + r[i]) : l[i];
        w.store (wp + (size_t) n, std::memory_order_release);
    }
    size_t written() const { return w.load (std::memory_order_acquire); }
    void copyLatest (float* dst, size_t n) const
    {
        const size_t wp = written();
        for (size_t i = 0; i < n; ++i) dst[i] = buf[(wp - n + i) & mask];
    }
private:
    std::vector<float> buf; size_t mask = 0; std::atomic<size_t> w { 0 };
};

class AnalyzerCore
{
public:
    static constexpr int kMaxFft = 16384;
    enum Stream { Pre = 0, Post = 1, Sc = 2 };

    AnalyzerCore() { for (auto& f : fifo) f.init(); for (auto& s : spec) for (auto& v : s) v.store (-140.f); }

    void prepare (double sampleRate) { fs = sampleRate; for (int s = 0; s < 3; ++s) { lastWritten[s] = fifo[s].written(); pw[s].assign (kMaxFft / 2 + 1, 0.f); } learnFft.init (kLearnFft); resetLearn(); }

    // audio thread
    void push (Stream s, const float* l, const float* r, int n) { fifo[s].push (l, r, n); }

    // worker thread (~30 Hz). fftSize: 2048..16384. tau: smoothing time constant in seconds.
    void update (int fftSize, float tau)
    {
        fftSize = std::clamp (fftSize, 1024, kMaxFft);
        if (fft.getSize() != fftSize) { fft.init (fftSize); win.resize ((size_t) fftSize); winSum = 0; for (int i = 0; i < fftSize; ++i) { win[(size_t) i] = (float) (0.5 - 0.5 * std::cos (2.0 * kPi * i / fftSize)); winSum += win[(size_t) i]; } buf.resize ((size_t) fftSize); for (auto& p : pw) std::fill (p.begin(), p.end(), 0.f); }
        for (int s = 0; s < 3; ++s)
        {
            const size_t wr = fifo[s].written();
            const size_t newSamples = wr - lastWritten[s];
            if (newSamples == 0) continue;
            lastWritten[s] = wr;
            bufCopy (s, fftSize);
            const float a = std::exp (-(float) std::min<size_t> (newSamples, (size_t) fftSize) / (float) (fs * std::max (0.005f, tau)));
            const int nb = fftSize / 2 + 1;
            for (int k = 0; k < nb; ++k)
            {
                const float m = 2.f * std::abs (cbuf[(size_t) k]) / (float) winSum;
                const float p = m * m;
                pw[s][(size_t) k] = pw[s][(size_t) k] * a + p * (1.f - a);
                spec[s][(size_t) k].store (10.f * std::log10 (std::max (1e-14f, pw[s][(size_t) k])), std::memory_order_relaxed);
            }
            specSize.store (fftSize);
        }
        updateLearn();
    }

    int getFftSize() const { return specSize.load(); }
    float getSpec (int s, int bin) const { return spec[s][(size_t) bin].load (std::memory_order_relaxed); }
    double getSampleRate() const { return fs; }

    // ---- long-term spectrum (pre stream) for Learn / Match capture
    void startLearn (int source = 0) { learning.store (false); learnSource.store (source); resetLearn(); learning.store (true); }
    void stopLearn() { learning.store (false); }
    bool isLearning() const { return learning.load(); }
    double learnedSeconds() const { return learnedFrames.load() * (double) kLearnHop / std::max (1.0, fs); }
    int learnedFrameCount() const { return learnedFrames.load(); }
    // average band power -> dB (returns false if nothing was captured)
    bool getLearned (float* dbOut) const
    {
        const int n = learnedFrames.load();
        if (n < 4) return false;
        for (int b = 0; b < kLearnBands; ++b) dbOut[b] = 10.f * std::log10 (std::max (1e-16, learnAcc[(size_t) b] / n));
        return true;
    }
    // short-term band spectrum (always updated) for instance overlays and group unmasking
    void getShortTerm (float* dbOut) const { for (int b = 0; b < kLearnBands; ++b) dbOut[b] = shortTerm[(size_t) b].load (std::memory_order_relaxed); }
    // the learn FFT works on the Pre stream; for tests the caller may feed frames directly
    void feedLearnFrame (const float* x1, int n) { analyseLearn (x1, n); }

private:
    static constexpr int kLearnFft = 8192, kLearnHop = 4096;

    void bufCopy (int s, int fftSize)
    {
        fifo[s].copyLatest (buf.data(), (size_t) fftSize);
        cbuf.assign ((size_t) fftSize, {});
        for (int i = 0; i < fftSize; ++i) cbuf[(size_t) i] = { buf[(size_t) i] * win[(size_t) i], 0.f };
        fft.forward (cbuf.data());
    }

    void resetLearn()
    {
        learnAcc.assign (kLearnBands, 0.0); learnedFrames.store (0);
        learnLast = fifo[learnSource.load() == 1 ? Sc : Pre].written();
        for (auto& v : shortTerm) v.store (-120.f);
    }

    void updateLearn()
    {
        const int src = learnSource.load() == 1 ? Sc : Pre;
        const size_t wr = fifo[src].written();
        if (wr - learnLast < (size_t) kLearnHop) return;
        learnLast = wr;
        std::vector<float> tmp (kLearnFft);
        fifo[src].copyLatest (tmp.data(), kLearnFft);
        analyseLearn (tmp.data(), kLearnFft);
    }

    void analyseLearn (const float* x, int n)
    {
        std::vector<std::complex<float>> c ((size_t) kLearnFft);
        double ener = 0;
        for (int i = 0; i < kLearnFft; ++i)
        {
            const float w = 0.5f - 0.5f * std::cos (2.f * (float) kPi * i / kLearnFft);
            const float v = i < n ? x[i] : 0.f;
            c[(size_t) i] = { v * w, 0.f };
            ener += (double) v * v;
        }
        learnFft.forward (c.data());
        const double wsum = kLearnFft * 0.5;
        double pwr[kLearnBands] = {};
        for (int k = 1; k < kLearnFft / 2; ++k)
        {
            const double f = k * fs / kLearnFft;
            if (f < 20.0 || f >= 20000.0) continue;
            const int b = (int) std::floor (std::log (f / 20.0) / std::log (1000.0) * kLearnBands);
            if (b < 0 || b >= kLearnBands) continue;
            const double m = 2.0 * std::abs (c[(size_t) k]) / wsum;
            pwr[b] += m * m;
        }
        for (int b = 0; b < kLearnBands; ++b) shortTerm[(size_t) b].store ((float) (10.0 * std::log10 (std::max (1e-14, pwr[b]))), std::memory_order_relaxed);
        if (! learning.load()) return;
        const double rmsDb = 10.0 * std::log10 (std::max (1e-14, ener / kLearnFft));
        if (rmsDb < -70.0) return;     // gate silence
        for (int b = 0; b < kLearnBands; ++b) learnAcc[(size_t) b] += pwr[b];
        learnedFrames.fetch_add (1);
    }

    double fs = 48000.0;
    SampleFifo fifo[3];
    size_t lastWritten[3] {};
    std::vector<float> pw[3];
    std::array<std::atomic<float>, kMaxFft / 2 + 1> spec[3];
    std::atomic<int> specSize { 4096 };
    FftT<float> fft;
    std::vector<float> win, buf, buf2;
    std::vector<std::complex<float>> cbuf;
    double winSum = 1.0;
    // learn
    FftT<float> learnFft;
    std::vector<double> learnAcc;
    std::atomic<int> learnedFrames { 0 };
    std::atomic<bool> learning { false };
    std::atomic<int> learnSource { 0 };
    size_t learnLast = 0;
    std::array<std::atomic<float>, kLearnBands> shortTerm;
};
} // namespace prism
