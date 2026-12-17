#pragma once
// JUCE-free resynthesis analysis: finds the pitch of a recorded note and measures the level of each
// of its first 64 harmonics in up to 32 frames across the sound, giving a Table the synth can scan.
#include "Spectrum.h"
#include <complex>

namespace hs
{
struct AnalysisResult
{
    bool ok = false;
    const char* error = "";
    Table table;
    float f0 = 0;          // Hz
    float startSec = 0, endSec = 0;
};

namespace detail
{
// YIN pitch estimate of x[0 .. w + maxLag). Returns 0 when nothing periodic was found.
inline double yin (const float* x, int w, int minLag, int maxLag, double fs, double* confidence)
{
    std::vector<double> d ((size_t) maxLag + 2, 0.0);
    for (int tau = 1; tau <= maxLag + 1; ++tau)
    {
        double s = 0;
        for (int j = 0; j < w; ++j) { const double e = (double) x[j] - (double) x[j + tau]; s += e * e; }
        d[(size_t) tau] = s;
    }
    // cumulative mean normalised difference
    std::vector<double> dn (d.size(), 1.0);
    double run = 0;
    for (int tau = 1; tau <= maxLag + 1; ++tau)
    {
        run += d[(size_t) tau];
        dn[(size_t) tau] = run > 0 ? d[(size_t) tau] * tau / run : 1.0;
    }
    int best = -1;
    for (int tau = std::max (2, minLag); tau <= maxLag; ++tau)
        if (dn[(size_t) tau] < 0.15 && dn[(size_t) tau] <= dn[(size_t) tau - 1] && dn[(size_t) tau] <= dn[(size_t) tau + 1]) { best = tau; break; }
    if (best < 0)
    {   // no dip under the threshold: take the global minimum
        double m = 1e9;
        for (int tau = std::max (2, minLag); tau <= maxLag; ++tau) if (dn[(size_t) tau] < m) { m = dn[(size_t) tau]; best = tau; }
    }
    if (best < 0) return 0;
    *confidence = 1.0 - dn[(size_t) best];
    const double a = dn[(size_t) best - 1], b = dn[(size_t) best], c = dn[(size_t) best + 1];
    const double den = a - 2 * b + c;
    const double off = std::fabs (den) > 1e-12 ? 0.5 * (a - c) / den : 0.0;
    return fs / ((double) best + std::max (-1.0, std::min (1.0, off)));
}

// Windowed DFT magnitude of x[0..n) at frequency f (Hz), scaled so a sine of amplitude A reads A.
inline double toneLevel (const float* x, const float* win, int n, double winSum, double f, double fs)
{
    const double w = 6.283185307179586 * f / fs;
    std::complex<double> rot (std::cos (w), -std::sin (w)), ph (1.0, 0.0), acc (0.0, 0.0);
    for (int i = 0; i < n; ++i)
    {
        acc += (double) (x[i] * win[i]) * ph;
        ph *= rot;
        if ((i & 255) == 255) ph /= std::abs (ph);
    }
    return 2.0 * std::abs (acc) / winSum;
}

inline void hann (std::vector<float>& w, int n, double& sum)
{
    w.resize ((size_t) n); sum = 0;
    for (int i = 0; i < n; ++i) { w[(size_t) i] = (float) (0.5 - 0.5 * std::cos (6.283185307179586 * (i + 0.5) / n)); sum += w[(size_t) i]; }
}
} // namespace detail

// Analyse a mono recording. f0Hint > 0 skips pitch detection (use it for sounds with a weak fundamental).
inline AnalysisResult analyse (const float* input, int numSamples, double fs, double f0Hint = 0)
{
    AnalysisResult r;
    if (input == nullptr || fs < 8000 || numSamples < (int) (fs * 0.05)) { r.error = "The sound is too short (it needs at least 50 ms)."; return r; }
    const int n = std::min (numSamples, (int) (fs * 30));
    std::vector<float> x (input, input + n);
    for (auto& v : x) if (! std::isfinite (v)) v = 0;

    // loudness envelope in 10 ms hops, to trim silence
    const int hop = std::max (1, (int) (fs * 0.01));
    std::vector<double> env;
    for (int i = 0; i + hop <= n; i += hop)
    {
        double s = 0; for (int j = 0; j < hop; ++j) s += (double) x[(size_t) (i + j)] * x[(size_t) (i + j)];
        env.push_back (std::sqrt (s / hop));
    }
    double peak = 0; size_t peakHop = 0;
    for (size_t k = 0; k < env.size(); ++k) if (env[k] > peak) { peak = env[k]; peakHop = k; }
    if (peak < 1e-5) { r.error = "The sound is silent."; return r; }
    size_t first = 0, last = env.size() - 1;
    while (first < env.size() && env[first] < peak * 0.03) ++first;
    while (last > first && env[last] < peak * 0.003) --last;
    const int start = (int) first * hop, end = std::min (n, (int) (last + 1) * hop);

    // pitch: YIN at several points in the loud part, median of the confident estimates
    double f0 = f0Hint;
    const int minLag = std::max (2, (int) (fs / 2000.0)), maxLag = (int) (fs / 35.0);
    const int w = (int) (fs * 0.04);
    if (! (f0 > 0))
    {
        std::vector<double> est;
        for (int k = 0; k < 7; ++k)
        {
            // around the peak first, then spread through the sound
            const int centre = k == 0 ? (int) peakHop * hop : start + (int) ((double) (end - start) * (0.1 + 0.13 * (k - 1)));
            const int s0 = std::max (0, std::min (centre - w / 2, n - w - maxLag - 2));
            if (s0 < 0 || s0 + w + maxLag + 2 > n) continue;
            double conf = 0;
            const double f = detail::yin (x.data() + s0, w, minLag, maxLag, fs, &conf);
            if (f > 0 && conf > 0.6) est.push_back (f);
        }
        if (est.empty()) { r.error = "No clear pitch found. Try a single sustained note."; return r; }
        std::sort (est.begin(), est.end());
        f0 = est[est.size() / 2];
    }

    // refine with a harmonic-sum search: +-3% on a short window at the peak, then +-0.3% and +-0.03%
    // on a long window (up to 0.4 s), where the upper harmonics pin the pitch down precisely
    std::vector<float> win; double winSum = 0;
    for (int stage = 0; stage < 3; ++stage)
    {
        const int len = stage == 0 ? std::min (n, std::max ((int) (12.0 * fs / f0), (int) (fs * 0.06)))
                                   : std::min (n, std::max ((int) (12.0 * fs / f0), std::min ((int) (fs * 0.4), end - start)));
        if (stage < 2) detail::hann (win, len, winSum);
        const int s0 = stage == 0 ? std::max (0, std::min ((int) peakHop * hop - len / 2, n - len))
                                  : std::max (0, std::min (std::max (start, (int) peakHop * hop - len / 4), n - len));
        const int H = std::max (1, std::min (stage == 0 ? 12 : 24, (int) (0.45 * fs / f0)));
        auto score = [&] (double f) { double s = 0; for (int h = 1; h <= H; ++h) s += detail::toneLevel (x.data() + s0, win.data(), len, winSum, f * h, fs); return s; };
        const double span = stage == 0 ? 0.03 : stage == 1 ? 0.003 : 0.0003;
        const int steps = stage == 0 ? 30 : 15;
        double best = f0, bestS = -1;
        for (int k = -steps; k <= steps; ++k)
        {
            const double f = f0 * (1.0 + span * k / steps);
            const double s = score (f);
            if (s > bestS) { bestS = s; best = f; }
        }
        f0 = best;
    }
    if (! (f0 > 20 && f0 < 5000)) { r.error = "The pitch is out of range (20 Hz to 5 kHz)."; return r; }

    // frames
    const double dur = (double) (end - start) / fs;
    const int frames = std::max (1, std::min (kMaxFrames, (int) std::lround (dur / 0.04)));
    const double frameSec = dur / frames;
    const int len = std::min (n, std::max ((int) (8.0 * fs / f0), (int) (fs * 0.03)));
    detail::hann (win, len, winSum);
    Table t;
    t.frames = frames; t.frameSec = (float) frameSec; t.f0 = (float) f0;
    t.amps.assign ((size_t) (frames * kPartials), 0.f);
    for (int k = 0; k < frames; ++k)
    {
        const int centre = start + (int) (((double) k + 0.5) * frameSec * fs);
        const int s0 = std::max (0, std::min (centre - len / 2, n - len));
        for (int h = 1; h <= kPartials; ++h)
        {
            if (f0 * h > 0.48 * fs) break;
            t.amps[(size_t) (k * kPartials + h - 1)] = (float) detail::toneLevel (x.data() + s0, win.data(), len, winSum, f0 * h, fs);
        }
    }
    float m = 0;
    for (float v : t.amps) m = std::max (m, v);
    if (! (m > 0)) { r.error = "No harmonics found."; return r; }
    for (auto& v : t.amps) { v /= m; if (v < 1e-4f) v = 0; }

    r.ok = true; r.table = std::move (t); r.f0 = (float) f0;
    r.startSec = (float) (start / fs); r.endSec = (float) (end / fs);
    return r;
}

// A frame of a table as a peak-normalised spectrum (for "copy to A / B").
inline Spectrum tableFrame (const Table& t, int frame)
{
    Spectrum a {};
    if (t.frames <= 0) return a;
    frame = std::max (0, std::min (t.frames - 1, frame));
    for (int i = 0; i < kPartials; ++i) a[(size_t) i] = t.at (frame, i);
    normalisePeak (a.data(), kPartials);
    return a;
}
} // namespace hs
