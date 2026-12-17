// Modal resonator bank: a set of exponentially decaying modes driven by an input signal.
// Shared building block with Physical Strings (plugins/physical-strings/Source/Engine/ModalBank.h)
// and the planned Bloom Verb spring mode. Each plug-in keeps its own copy so its build stays
// self-contained; this copy adds in-place retuning (setMode) and weighted two-output reads
// (processWeighted), which Acoustic Body needs for its two virtual mics. Pure C++, header only.
//
// Each mode is a complex one-pole z[n] = p z[n-1] + g x[n], p = r e^{jw}. The coupled (rotation)
// form keeps low, long-ringing modes accurately tuned in float. Acoustic Body reads Re(z), which is
// in phase with the input at resonance, so a mode adds to the direct signal instead of cancelling it.
#pragma once
#include <algorithm>
#include <cmath>

namespace ab
{
class ModalBank
{
public:
    static constexpr int kMaxModes = 24;

    void clear() { n = 0; }
    void silence() { for (int i = 0; i < kMaxModes; ++i) re[i] = im[i] = 0; }
    int size() const { return n; }
    void setSize (int count) { n = std::clamp (count, 0, kMaxModes); }

    // Retunes mode i in place, keeping its state, so a sweep or body change does not click.
    // Modes at or above 0.47 fs are muted (gain 0, fast decay).
    void setMode (int i, double freqHz, double t60Seconds, double gain, double fs)
    {
        if (i < 0 || i >= kMaxModes) return;
        if (freqHz <= 0 || freqHz >= 0.47 * fs) { cr[i] = ci[i] = 0; g[i] = 0; return; }
        const double w = 2.0 * 3.14159265358979323846 * freqHz / fs;
        const double r = std::exp (-6.907755 / (std::max (1e-3, t60Seconds) * fs));
        cr[i] = (float) (r * std::cos (w));
        ci[i] = (float) (r * std::sin (w));
        g[i] = (float) gain;
    }

    // Imaginary-part sum (the Physical Strings read).
    float process (float x)
    {
        float y = 0;
        for (int i = 0; i < n; ++i)
        {
            const float nr = cr[i] * re[i] - ci[i] * im[i] + g[i] * x;
            const float ni = ci[i] * re[i] + cr[i] * im[i];
            re[i] = nr; im[i] = ni;
            y += ni;
        }
        return y;
    }

    // Advances every mode once and returns two weighted sums of the real parts.
    void processWeighted (float x, const float* wA, const float* wB, float& yA, float& yB)
    {
        float a = 0, b = 0;
        for (int i = 0; i < n; ++i)
        {
            const float nr = cr[i] * re[i] - ci[i] * im[i] + g[i] * x;
            const float ni = ci[i] * re[i] + cr[i] * im[i];
            re[i] = nr; im[i] = ni;
            a += wA[i] * nr; b += wB[i] * nr;
        }
        yA = a; yB = b;
    }

    float energy() const
    {
        float e = 0;
        for (int i = 0; i < n; ++i) e += re[i] * re[i] + im[i] * im[i];
        return e;
    }

    // Flushes tiny states to zero (cheap denormal guard for hosts without FTZ).
    void flushTiny()
    {
        for (int i = 0; i < n; ++i)
            if (std::abs (re[i]) + std::abs (im[i]) < 1e-20f) re[i] = im[i] = 0;
    }

private:
    int n = 0;
    float re[kMaxModes] {}, im[kMaxModes] {}, cr[kMaxModes] {}, ci[kMaxModes] {}, g[kMaxModes] {};
};
} // namespace ab
