// Transcribe Lab - live readouts of what is playing: YIN pitch and a per-key spectrum (JUCE-free).
#pragma once
#include "Dsp.h"
#include <algorithm>
#include <array>
#include <vector>

namespace tl
{
// YIN (de Cheveigne and Kawahara 2002). Returns Hz, or 0 when there is no clear pitch.
// clarity is 1 - the dip of the normalised difference function (1 = perfectly periodic).
inline float yinPitch (const float* x, int n, double sr, float& clarity, float fmin = 50.f, float fmax = 1400.f)
{
    clarity = 0;
    const int tauMax = std::min (n / 2, (int) (sr / fmin)), tauMin = std::max (2, (int) (sr / fmax));
    const int W = n - tauMax;
    if (W < 64 || tauMax <= tauMin + 2) return 0;
    double energy = 0; for (int i = 0; i < n; ++i) energy += (double) x[i] * x[i];
    if (energy / n < 1e-8) return 0;
    std::vector<float> d ((size_t) tauMax + 1, 0.f);
    for (int tau = 1; tau <= tauMax; ++tau)
    {
        double s = 0;
        for (int i = 0; i < W; ++i) { const double v = (double) x[i] - x[i + tau]; s += v * v; }
        d[(size_t) tau] = (float) s;
    }
    d[0] = 1;
    double run = 0;
    for (int tau = 1; tau <= tauMax; ++tau) { run += d[(size_t) tau]; d[(size_t) tau] = run > 0 ? (float) (d[(size_t) tau] * tau / run) : 1.f; }
    int tau = -1;
    for (int t = tauMin; t < tauMax; ++t)
        if (d[(size_t) t] < 0.15f)
        {
            while (t + 1 < tauMax && d[(size_t) t + 1] < d[(size_t) t]) ++t;
            tau = t; break;
        }
    if (tau < 0)
    {
        int best = tauMin; for (int t = tauMin; t < tauMax; ++t) if (d[(size_t) t] < d[(size_t) best]) best = t;
        if (d[(size_t) best] > 0.35f) return 0;
        tau = best;
    }
    clarity = std::clamp (1.f - d[(size_t) tau], 0.f, 1.f);
    float shift = 0;
    if (tau > 1 && tau < tauMax)
    {
        const float a = d[(size_t) tau - 1], b = d[(size_t) tau], c = d[(size_t) tau + 1], den = a - 2 * b + c;
        if (std::abs (den) > 1e-9f) shift = std::clamp (0.5f * (a - c) / den, -1.f, 1.f);
    }
    return (float) (sr / (tau + shift));
}

// Energy at each piano key (MIDI 21..108) from an 8192-point spectrum, 0..1 on a 48 dB scale.
class KeySpectrum
{
public:
    static constexpr int Order = 13, N = 1 << Order, Lo = 21, Hi = 108, Keys = Hi - Lo + 1;
    KeySpectrum() : fft (Order), win (hann (N)), buf ((size_t) N) {}
    // x must hold N samples (oldest first).
    std::array<float, Keys> analyse (const float* x, double sr, float tuningCents)
    {
        for (int i = 0; i < N; ++i) buf[(size_t) i] = cpx (x[i] * win[(size_t) i], 0.f);
        fft.forward (buf.data());
        std::array<float, Keys> out {};
        const double ref = 440.0 * std::pow (2.0, tuningCents / 1200.0);
        float mx = 1e-9f;
        for (int m = Lo; m <= Hi; ++m)
        {
            const double f = ref * std::pow (2.0, (m - 69) / 12.0);
            const double kl = f * std::pow (2.0, -0.5 / 12) * N / sr, kh = f * std::pow (2.0, 0.5 / 12) * N / sr;
            int a = (int) std::ceil (kl), b = (int) std::floor (kh);
            if (b < a) a = b = (int) std::lround (f * N / sr);
            float v = 0;
            for (int k = std::max (1, a); k <= std::min (N / 2, b); ++k) v = std::max (v, std::abs (buf[(size_t) k]));
            out[(size_t) (m - Lo)] = v; mx = std::max (mx, v);
        }
        const float floorAbs = N * 0.25f * 1e-4f;   // about -80 dBFS: below this nothing lights up
        for (auto& v : out)
        {
            if (mx < floorAbs) { v = 0; continue; }
            const float db = 20.f * std::log10 (std::max (v, 1e-9f) / mx);
            v = std::clamp (1.f + db / 48.f, 0.f, 1.f);
        }
        return out;
    }
private:
    FFT fft;
    std::vector<float> win;
    std::vector<cpx> buf;
};
} // namespace tl
