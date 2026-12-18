// Modal resonator bank: a set of exponentially decaying modes driven by an input signal.
// Shared building block for Physical Strings (tines, bars, combs), and planned for
// Acoustic Body and the Bloom Verb spring mode. Pure C++, header only.
//
// Each mode is a complex one-pole z[n] = p z[n-1] + g x[n], p = r e^{jw}, output Im(z).
// The coupled (rotation) form keeps low, long-ringing modes accurately tuned in float,
// which a direct-form two-pole resonator does not. An impulse of unit area excites a
// mode to amplitude g; a longer pulse excites high modes less (its spectrum rolls off),
// so contact time alone gives the mallet or plectrum its brightness.
#pragma once
#include <algorithm>
#include <cmath>

namespace ps
{
class ModalBank
{
public:
    static constexpr int kMaxModes = 24;

    void clear() { n = 0; lastPitch = 1.0f; }
    void silence() { for (int i = 0; i < n; ++i) re[i] = im[i] = 0; }
    int size() const { return n; }

    // freqHz must be below Nyquist; modes at or above 0.47 fs are dropped. Returns the mode index or -1.
    int addMode(double freqHz, double t60Seconds, double gain, double fs)
    {
        if (n >= kMaxModes || freqHz <= 0 || freqHz >= 0.47 * fs || gain == 0) return -1;
        const int i = n++;
        w[i] = (float) (2.0 * 3.14159265358979323846 * freqHz / fs);
        rad[i] = (float) std::exp(-6.907755 / (std::max(1e-3, t60Seconds) * fs));
        g[i] = (float) gain;
        re[i] = im[i] = 0;
        updateCoeff(i, lastPitch);
        return i;
    }

    // Scales every mode's frequency (drift, pitch bend). Cheap to call per sub-block.
    void setPitch(float factor)
    {
        if (std::abs(factor - lastPitch) < 1e-7f) return;
        lastPitch = factor;
        for (int i = 0; i < n; ++i) updateCoeff(i, factor);
    }

    // Extra damping applied to every mode (key up): multiplies each pole radius.
    void scaleDecay(float mul) { for (int i = 0; i < n; ++i) { rad[i] *= mul; updateCoeff(i, lastPitch); } }

    float process(float x)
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

    // Current (signed) output of one mode, for nonlinear add-ons such as a buzzing contact.
    float modeOutput(int i) const { return i >= 0 && i < n ? im[i] : 0.0f; }
    float modeAmplitude(int i) const { return i >= 0 && i < n ? std::sqrt(re[i] * re[i] + im[i] * im[i]) : 0.0f; }

    float energy() const
    {
        float e = 0;
        for (int i = 0; i < n; ++i) e += re[i] * re[i] + im[i] * im[i];
        return e;
    }

private:
    void updateCoeff(int i, float pitch)
    {
        const float ww = std::min(w[i] * pitch, 3.0f);
        cr[i] = rad[i] * std::cos(ww);
        ci[i] = rad[i] * std::sin(ww);
    }

    int n = 0;
    float lastPitch = 1.0f;
    float re[kMaxModes] {}, im[kMaxModes] {}, cr[kMaxModes] {}, ci[kMaxModes] {}, w[kMaxModes] {}, rad[kMaxModes] {}, g[kMaxModes] {};
};
} // namespace ps
