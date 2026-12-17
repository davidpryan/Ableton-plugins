// Destruction: crushing compression, bias-starved gating, bit reduction, sample-rate reduction and a
// darkness filter. Built for the drum-bus and lo-fi end of the colour range.
#pragma once
#include "AnalogDsp.h"

namespace analog
{
class Destroyer
{
public:
    struct Params
    {
        float crush = 0.3f;     // 0..1 squash into a pumping, clipped wall
        float bits = 16.0f;     // 1..16 (continuous)
        float rateHz = 48000.0f; // sample-and-hold rate
        float dark = 0.0f;      // 0..1 low-pass from 18 kHz down to 300 Hz
        float starve = 0.0f;    // 0..1 dying-battery gating
    };

    void prepare(double sampleRate, double baseRate)
    {
        fs = sampleRate; base = baseRate;
        for (int c = 0; c < 2; ++c)
        {
            env[c].setTimes(0.3, 60.0, fs);
            dc[c].setCutoff(8.0, fs);
        }
        lastDark = -1.0f;
        setParams(p);
        reset();
    }
    void reset()
    {
        for (int c = 0; c < 2; ++c) { env[c].reset(); dc[c].reset(); lp[c].reset(); lp2[c].reset(); hold[c] = 0; }
        phase = 1.0;
    }
    void setParams(const Params& np)
    {
        p = np;
        p.bits = clampf(p.bits, 1.0f, 16.0f);
        if (std::abs(p.dark - lastDark) > 1.0e-4f)
        {
            lastDark = p.dark;
            const double hz = std::min(18000.0 * std::pow(300.0 / 18000.0, (double) p.dark), fs * 0.45);
            for (int c = 0; c < 2; ++c) { lp[c].lowpass(hz, 0.9, fs); lp2[c].lowpass(hz, 0.6, fs); }
        }
        thr = dbToGain(-3.0f - 33.0f * p.crush);
        step = 2.0f / std::pow(2.0f, p.bits);
        rateOn = p.rateHz < base * 0.49;
        rateInc = rateOn ? p.rateHz / fs : 1.0;
    }

    inline void process(float& l, float& r, float drive, bool mono)
    {
        // one shared sample-and-hold clock so both channels decimate together
        bool tick = true;
        if (rateOn) { phase += rateInc; tick = phase >= 1.0; if (tick) phase -= std::floor(phase); }
        l = channel(0, l, drive, tick);
        r = mono ? l : channel(1, r, drive, tick);
    }

    static float previewCurve(const Params& p, float x)
    {
        const float s = 2.0f / std::pow(2.0f, clampf(p.bits, 1.0f, 16.0f));
        float y = std::tanh(x * (1.0f + 3.0f * p.crush));
        y = std::round(y / s) * s;
        return y;
    }

private:
    inline float channel(int c, float x, float drive, bool tick)
    {
        float u = x * drive;
        if (p.crush > 0.0f)
        {
            // brick-wall-ish compressor with a fast attack and a slow release: it pumps, then clips
            const float e = env[c].process(u);
            const float gr = e > thr ? std::pow(thr / e, 0.5f + 0.5f * p.crush) : 1.0f;
            const float mk = std::pow(1.0f / thr, 0.7f * p.crush);
            u = std::tanh(u * gr * mk * (1.0f + 2.0f * p.crush)) / (1.0f + 0.5f * p.crush);
        }
        if (p.starve > 0.0f)
        {
            // a starved transistor chokes on quiet signal: smooth gate around a threshold plus a bias shift
            const float t = 0.02f + 0.25f * p.starve * p.starve, a2 = u * u;
            u = u * a2 / (a2 + t * t) + 0.08f * p.starve * std::abs(u);
        }
        if (p.bits < 15.9f) u = std::round(u / step) * step;
        if (tick) hold[c] = u;
        float y = rateOn ? hold[c] : u;
        if (p.dark > 0.001f) y = lp2[c].process(lp[c].process(y));
        y -= dc[c].lp(y);
        return y * (drive > 1.0f ? 1.0f / std::sqrt(drive) : 1.0f / std::max(drive, 1.0e-3f));
    }

    Params p;
    double fs = 48000.0, base = 48000.0, phase = 1.0, rateInc = 1.0;
    bool rateOn = false;
    float thr = 0.5f, step = 0.0f, lastDark = -1.0f, hold[2] { 0, 0 };
    Envelope env[2];
    OnePole dc[2];
    Biquad lp[2], lp2[2];
};
} // namespace analog
