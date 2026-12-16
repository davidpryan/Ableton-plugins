// Guitar tuner pitch detection (YIN). Runs on the UI thread on a copy of recent input. Pure C++.
#pragma once
#include <cmath>
#include <string>
#include <vector>

namespace sa
{
struct TunerReading
{
    bool valid = false;
    float hz = 0;
    int midiNote = 0;
    float cents = 0;
    std::string noteName() const
    {
        static const char* n[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
        if (!valid) return "-";
        return std::string(n[((midiNote % 12) + 12) % 12]) + std::to_string(midiNote / 12 - 1);
    }
};

// x: mono samples at rate fs (a few thousand). Detects 30 Hz .. 1.4 kHz.
inline TunerReading detectPitch(const float* x, int n, double fs, float threshold = 0.12f)
{
    TunerReading r;
    if (n < 256) return r;
    double energy = 0;
    for (int i = 0; i < n; ++i) energy += (double) x[i] * x[i];
    if (energy / n < 1.0e-7) return r; // too quiet

    const int maxTau = std::min(n / 2, (int) (fs / 30.0));
    const int minTau = std::max(2, (int) (fs / 1400.0));
    const int w = n - maxTau;
    if (w < 64) return r;
    std::vector<float> d((size_t) maxTau + 1, 0.0f);
    for (int tau = 1; tau <= maxTau; ++tau)
    {
        double s = 0;
        for (int i = 0; i < w; ++i)
        {
            const double v = (double) x[i] - x[i + tau];
            s += v * v;
        }
        d[(size_t) tau] = (float) s;
    }
    // cumulative mean normalised difference
    double run = 0;
    d[0] = 1;
    for (int tau = 1; tau <= maxTau; ++tau)
    {
        run += d[(size_t) tau];
        d[(size_t) tau] = run > 0 ? (float) (d[(size_t) tau] * tau / run) : 1.0f;
    }
    int best = -1;
    for (int tau = minTau; tau < maxTau; ++tau)
    {
        if (d[(size_t) tau] < threshold)
        {
            while (tau + 1 < maxTau && d[(size_t) tau + 1] < d[(size_t) tau]) ++tau;
            best = tau;
            break;
        }
    }
    if (best < 0) return r;
    // parabolic interpolation
    float t = (float) best;
    if (best > 1 && best < maxTau)
    {
        const float a = d[(size_t) best - 1], b = d[(size_t) best], c = d[(size_t) best + 1];
        const float den = a - 2 * b + c;
        if (std::abs(den) > 1.0e-9f) t += 0.5f * (a - c) / den;
    }
    r.hz = (float) (fs / t);
    const float note = 69.0f + 12.0f * std::log2(r.hz / 440.0f);
    r.midiNote = (int) std::lround(note);
    r.cents = (note - (float) r.midiNote) * 100.0f;
    r.valid = true;
    return r;
}
} // namespace sa
