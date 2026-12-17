#pragma once
// Low End Lab DSP. Plain C++17, no JUCE dependency, so it can be unit tested on its own.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>
#include <atomic>

namespace lowend
{
constexpr float kPi = 3.14159265358979f;

// Direct form I biquad (state always initialised).
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
    void reset() { x1 = x2 = y1 = y2 = 0; }
    void set (float nb0, float nb1, float nb2, float a0, float na1, float na2)
    { b0 = nb0 / a0; b1 = nb1 / a0; b2 = nb2 / a0; a1 = na1 / a0; a2 = na2 / a0; }
    void lowpass (double sr, float f, float q = 0.70710678f)
    {
        f = std::min (f, (float) (sr * 0.45)); const float w = 2 * kPi * f / (float) sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void highpass (double sr, float f, float q = 0.70710678f)
    {
        f = std::min (f, (float) (sr * 0.45)); const float w = 2 * kPi * f / (float) sr, c = std::cos (w), al = std::sin (w) / (2 * q);
        set ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    inline float process (float x)
    {
        const float y = b0 * x + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2;
        x2 = x1; x1 = x; y2 = y1; y1 = y; return y;
    }
};

// Linkwitz-Riley 4th order = two cascaded Butterworth biquads.
struct LR4
{
    Biquad s1, s2;
    void lowpass (double sr, float f) { s1.lowpass (sr, f); s2.lowpass (sr, f); }
    void highpass (double sr, float f) { s1.highpass (sr, f); s2.highpass (sr, f); }
    void reset() { s1.reset(); s2.reset(); }
    inline float process (float x) { return s2.process (s1.process (x)); }
};

inline float flush (float v) { return std::fabs (v) < 1e-20f ? 0.f : v; }

// Estimates the fundamental of the low band (kick or bass) from a decimated ring buffer.
class PitchTracker
{
public:
    static constexpr int kSize = 4096;
    void prepare (double sr)
    {
        decim = std::max (1, (int) (sr / 6000.0)); effRate = sr / decim;
        lp1.lowpass (sr, 240.f); lp2.lowpass (sr, 240.f); lp1.reset(); lp2.reset();
        std::fill (ring.begin(), ring.end(), 0.f); count = 0; writePos.store (0);
    }
    // audio thread
    inline void push (float x)
    {
        const float y = lp2.process (lp1.process (x));
        if (++count >= decim) { count = 0; const int w = writePos.load (std::memory_order_relaxed); ring[(size_t) w] = y; writePos.store ((w + 1) & (kSize - 1), std::memory_order_release); }
    }
    // message thread. Returns frequency in Hz, or 0 when there is no stable low pitch.
    float analyse (float* levelDb = nullptr) const
    {
        constexpr int N = 2048;
        std::vector<float> x (N);
        const int w = writePos.load (std::memory_order_acquire);
        double e = 0;
        for (int i = 0; i < N; ++i) { x[(size_t) i] = ring[(size_t) ((w - N + i) & (kSize - 1))]; e += (double) x[(size_t) i] * x[(size_t) i]; }
        const float rms = (float) std::sqrt (e / N);
        if (levelDb) *levelDb = 20.f * std::log10 (std::max (rms, 1e-6f));
        if (rms < 0.003f) return 0.f; // below about -50 dBFS
        const int minLag = std::max (2, (int) (effRate / 220.0)), maxLag = std::min (N / 2, (int) (effRate / 24.0));
        std::vector<float> nsdf ((size_t) maxLag + 2, 0.f);
        const int M = N - maxLag;
        for (int t = minLag - 1; t <= maxLag + 1; ++t)
        {
            double acf = 0, m = 0;
            for (int i = 0; i < M; ++i) { acf += (double) x[(size_t) i] * x[(size_t) (i + t)]; m += (double) x[(size_t) i] * x[(size_t) i] + (double) x[(size_t) (i + t)] * x[(size_t) (i + t)]; }
            nsdf[(size_t) t] = m > 1e-12 ? (float) (2.0 * acf / m) : 0.f;
        }
        // key maxima: peaks of positive lobes
        std::vector<std::pair<int, float>> peaks;
        int t = minLag;
        while (t < maxLag && nsdf[(size_t) t] > 0.f) ++t;           // skip the zero-lag lobe
        while (t <= maxLag)
        {
            while (t <= maxLag && nsdf[(size_t) t] <= 0.f) ++t;
            int best = -1; float bv = 0;
            while (t <= maxLag && nsdf[(size_t) t] > 0.f) { if (nsdf[(size_t) t] > bv) { bv = nsdf[(size_t) t]; best = t; } ++t; }
            if (best > 0) peaks.push_back ({ best, bv });
        }
        if (peaks.empty()) return 0.f;
        float gmax = 0; for (auto& p : peaks) gmax = std::max (gmax, p.second);
        if (gmax < 0.8f) return 0.f;                                  // not periodic enough
        for (auto& p : peaks)
            if (p.second >= 0.93f * gmax)
            {
                const int k = p.first; const float a = nsdf[(size_t) k - 1], b = nsdf[(size_t) k], c = nsdf[(size_t) k + 1];
                const float den = a - 2 * b + c, shift = std::fabs (den) > 1e-9f ? 0.5f * (a - c) / den : 0.f;
                return (float) (effRate / (k + std::max (-1.f, std::min (1.f, shift))));
            }
        return 0.f;
    }
private:
    int decim = 7, count = 0; double effRate = 6000;
    Biquad lp1, lp2;
    std::array<float, kSize> ring {};
    std::atomic<int> writePos { 0 };
};

struct Params
{
    float monoFreq = 120.f, monoAmt = 1.f;                       // mono below
    float harmFreq = 80.f, harmDrive = 0.5f, harmMix = 0.f, harmTone = 3000.f; int harmType = 2; // harmonics (0 even, 1 odd, 2 both)
    float rumbleMix = 0.f, rumbleDecay = 2.5f, rumbleFreq = 100.f, rumbleDuck = 0.6f;           // techno rumble
};

class LowEndEngine
{
public:
    void prepare (double rate)
    {
        sr = rate;
        for (auto* f : { &monoLpL, &monoLpR, &monoHpL, &monoHpR, &hLow }) f->reset();
        hHp1.reset(); hHp2.reset(); hLp.reset(); rLowIn.reset(); rOutLp1.reset(); rOutLp2.reset(); rOutHp.reset();
        static const float combMs[4] = { 31.1f, 37.3f, 43.9f, 51.7f }, apMs[2] = { 5.3f, 1.7f };
        for (int i = 0; i < 4; ++i) { comb[i].buf.assign ((size_t) (rate * combMs[i] * 0.001) + 1, 0.f); comb[i].pos = 0; comb[i].lp = 0.f; }
        for (int i = 0; i < 2; ++i) { ap[i].buf.assign ((size_t) (rate * apMs[i] * 0.001) + 1, 0.f); ap[i].pos = 0; }
        env = 0.f; dcX = dcY = 0.f; lastMono = -1.f; lastHarm = lastRumble = -1.f; lastRumbleF = lastRumbleDecay = -1.f; lastTone = -1.f;
        envA = std::exp (-1.f / (0.001f * (float) rate)); envR = std::exp (-1.f / (0.15f * (float) rate));
        tracker.prepare (rate);
        mixSmooth = 0.f;
    }

    // Returns the peak of the harmonic/rumble side-chain energy for metering via lastLowCorr.
    void process (float* l, float* r, int n, bool stereo, const Params& p)
    {
        updateCoeffs (p);
        const float hGain = p.harmMix * 1.5f, rGain = p.rumbleMix * 2.5f, drive = 1.f + p.harmDrive * 14.f;
        const float duck = p.rumbleDuck;
        double sumLR = 0, sumLL = 0, sumRR = 0;
        for (int i = 0; i < n; ++i)
        {
            const float inL = l[i], inR = stereo ? r[i] : l[i];
            const float mid = 0.5f * (inL + inR);

            // --- mono below: LR4 split, sum the lows towards mono
            const float lowL = monoLpL.process (inL), lowR = monoLpR.process (inR);
            const float hiL = monoHpL.process (inL), hiR = monoHpR.process (inR);
            const float lowMid = 0.5f * (lowL + lowR);
            float outL = hiL + lowL + p.monoAmt * (lowMid - lowL);
            float outR = hiR + lowR + p.monoAmt * (lowMid - lowR);
            sumLR += (double) lowL * lowR; sumLL += (double) lowL * lowL; sumRR += (double) lowR * lowR;

            // --- bass harmonics: saturate the low band, keep only what lies above the fundamental
            if (hGain > 0.f)
            {
                float s = hLow.process (mid);
                float x = s * drive;
                float odd = std::tanh (x), even = std::fabs (std::tanh (x)) - 0.5f;
                float sh = p.harmType == 1 ? odd : p.harmType == 0 ? even * 2.f : 0.5f * (odd + even * 2.f);
                // DC blocker (the rectified path carries a DC offset)
                const float dc = sh - dcX + 0.995f * dcY; dcX = sh; dcY = flush (dc); sh = dc;
                float h = hHp2.process (hHp1.process (sh));
                h = hLp.process (h);
                // scale back by the drive so quiet material does not just get louder
                const float gain = hGain / std::max (1.f, std::sqrt (drive));
                const float add = h * gain;
                outL += add; outR += add;
            }

            // --- techno rumble: low-passed input into a dense reverb, filtered and ducked by the dry signal
            const float lowIn = rLowIn.process (mid);
            const float a = std::fabs (lowIn);
            env = a > env ? envA * env + (1 - envA) * a : envR * env + (1 - envR) * a; env = flush (env);
            if (rGain > 0.f || mixSmooth > 1e-4f)
            {
                float acc = 0;
                const float in = lowIn * 0.5f;
                for (auto& c : comb)
                {
                    const float y = c.buf[(size_t) c.pos];
                    c.lp = flush (y * (1.f - damp) + c.lp * damp);
                    c.buf[(size_t) c.pos] = flush (in + c.lp * c.g);
                    if (++c.pos >= (int) c.buf.size()) c.pos = 0;
                    acc += y;
                }
                acc *= 0.5f;
                for (auto& q : ap)
                {
                    const float z = q.buf[(size_t) q.pos], v = acc + z * 0.5f;
                    q.buf[(size_t) q.pos] = flush (v); acc = z - 0.5f * v;
                    if (++q.pos >= (int) q.buf.size()) q.pos = 0;
                }
                float rum = rOutHp.process (rOutLp2.process (rOutLp1.process (acc)));
                const float dg = 1.f - duck * std::min (1.f, env * 4.f);
                mixSmooth += (rGain - mixSmooth) * 0.002f;
                const float add = rum * dg * mixSmooth;
                outL += add; outR += add;
            }
            // hard safety: never output NaN/inf from internal blowups
            if (! std::isfinite (outL)) outL = 0.f;
            if (! std::isfinite (outR)) outR = 0.f;
            l[i] = outL; if (stereo) r[i] = outR;
            tracker.push (mid);
        }
        const double d = std::sqrt (sumLL * sumRR);
        lowCorr.store (d > 1e-12 ? (float) (sumLR / d) : 1.f);
    }

    PitchTracker& getTracker() { return tracker; }
    const PitchTracker& getTracker() const { return tracker; }
    float getLowCorrelation() const { return lowCorr.load(); }

private:
    struct Comb { std::vector<float> buf; int pos = 0; float lp = 0.f, g = 0.f; };
    struct Ap { std::vector<float> buf; int pos = 0; };

    void updateCoeffs (const Params& p)
    {
        if (p.monoFreq != lastMono)
        {
            lastMono = p.monoFreq;
            monoLpL.lowpass (sr, p.monoFreq); monoLpR.lowpass (sr, p.monoFreq);
            monoHpL.highpass (sr, p.monoFreq); monoHpR.highpass (sr, p.monoFreq);
        }
        if (p.harmFreq != lastHarm)
        {
            lastHarm = p.harmFreq;
            hLow.lowpass (sr, p.harmFreq * 1.5f);
            hHp1.highpass (sr, p.harmFreq * 1.35f); hHp2.highpass (sr, p.harmFreq * 1.35f);
        }
        if (p.harmTone != lastTone) { lastTone = p.harmTone; hLp.lowpass (sr, p.harmTone); }
        if (p.rumbleFreq != lastRumbleF)
        {
            lastRumbleF = p.rumbleFreq;
            rLowIn.lowpass (sr, 250.f);
            rOutLp1.lowpass (sr, p.rumbleFreq, 0.8f); rOutLp2.lowpass (sr, p.rumbleFreq, 0.6f);
            rOutHp.highpass (sr, 28.f);
        }
        if (p.rumbleDecay != lastRumbleDecay)
        {
            lastRumbleDecay = p.rumbleDecay;
            for (auto& c : comb) { const float sec = (float) c.buf.size() / (float) sr; c.g = std::min (0.985f, std::pow (10.f, -3.f * sec / std::max (0.1f, p.rumbleDecay))); }
        }
    }

    double sr = 44100;
    LR4 monoLpL, monoLpR, monoHpL, monoHpR;
    LR4 hLow; Biquad hHp1, hHp2, hLp;
    Biquad rLowIn, rOutLp1, rOutLp2, rOutHp;
    Comb comb[4]; Ap ap[2];
    float damp = 0.35f, env = 0.f, envA = 0.f, envR = 0.f, dcX = 0.f, dcY = 0.f, mixSmooth = 0.f;
    float lastMono = -1.f, lastHarm = -1.f, lastRumble = -1.f, lastRumbleF = -1.f, lastRumbleDecay = -1.f, lastTone = -1.f;
    std::atomic<float> lowCorr { 1.f };
    PitchTracker tracker;
};

// ---- note helpers for the tuning check ----
inline float hzToMidi (float hz) { return 69.f + 12.f * std::log2 (hz / 440.f); }
inline const char* noteName (int pc) { static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; return n[((pc % 12) + 12) % 12]; }
}
