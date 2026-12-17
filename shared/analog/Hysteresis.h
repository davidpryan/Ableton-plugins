// Jiles-Atherton magnetic hysteresis, the core of the tape model.
// Solved per sample with second-order Runge-Kutta, after Chowdhury, "Real-time physical modelling
// for analog tape machines" (DAFx 2019). Run it oversampled: at 2x and above it is stable and clean.
#pragma once
#include "AnalogDsp.h"

namespace analog
{
struct HysteresisParams
{
    double drive = 0.5;  // 0..1: steepness of the magnetisation curve (higher = saturates sooner)
    double sat = 0.5;    // 0..1: saturation level (higher = lower ceiling)
    double width = 0.5;  // 0..1: loop width (higher = more hysteresis, i.e. lower tape bias)
};

class Hysteresis
{
public:
    void setParams(const HysteresisParams& p)
    {
        Ms = 0.5 + 1.5 * (1.0 - std::clamp(p.sat, 0.0, 1.0));
        a = Ms / (0.01 + 6.0 * std::clamp(p.drive, 0.0, 1.0));
        c = std::sqrt(1.0 - std::clamp(p.width, 0.0, 0.99)) - 0.01;
        nc = 1.0 - c;
        MsOa = Ms / a;
        MsOaTAlpha = kAlpha * MsOa;
        limit = Ms * 1.5;
    }
    void prepare(double sampleRate) { T = 1.0 / sampleRate; }
    // after a reset the first sample primes the field history, so a reset mid-signal doesn't kick the model
    void reset() { M = Hp = Hdp = 0.0; primed = false; }
    double saturation() const { return Ms; }

    inline float process(float xin)
    {
        const double H = xin;
        if (!primed) { primed = true; Hp = H; Hdp = 0.0; M = Ms * langevin(H / a); } // start on the anhysteretic curve
        const double Hd = deriv(H);
        const double k1 = T * dMdt(M, Hp, Hdp);
        const double k2 = T * dMdt(M + 0.5 * k1, 0.5 * (H + Hp), 0.5 * (Hd + Hdp));
        double m = M + k2;
        if (!isFinite(m)) m = 0.0;
        M = std::clamp(m, -limit, limit);
        Hp = H; Hdp = Hd;
        return (float) M;
    }

    // Static magnetisation curve (no loop), for curve displays.
    static float anhysteretic(const HysteresisParams& p, float x)
    {
        Hysteresis h; h.setParams(p);
        return (float) (h.Ms * langevin(x / h.a));
    }

    // Small-signal gain dM/dH for these settings, measured on a quiet 100 Hz sine at 48 kHz.
    // Divide the output by it to get unity gain at low level. Costs ~10k model steps: call off the audio thread.
    static double smallSignalGain(const HysteresisParams& p)
    {
        Hysteresis h; h.setParams(p); h.prepare(48000.0); h.reset();
        const double fs = 48000.0, f = 100.0, amp = 0.1;
        const int period = 480, cycles = 8;
        double re = 0, im = 0;
        for (int n = 0; n < period * cycles; ++n)
        {
            const double ph = 2.0 * kPi * f * n / fs;
            const double y = h.process((float) (amp * std::sin(ph)));
            if (n >= period * (cycles - 2)) { re += y * std::sin(ph); im += y * std::cos(ph); }
        }
        const double g = 2.0 * std::sqrt(re * re + im * im) / (2.0 * period) / amp;
        return g > 1.0e-6 ? g : 1.0;
    }

private:
    static constexpr double kAlpha = 1.6e-3, kK = 0.47875, kDAlpha = 0.75;
    static inline double langevin(double q) { return std::abs(q) < 1.0e-3 ? q / 3.0 : 1.0 / std::tanh(q) - 1.0 / q; }

    // alpha-transform derivative (damped bilinear) of the applied field
    inline double deriv(double H) const { return ((1.0 + kDAlpha) / T) * (H - Hp) - kDAlpha * Hdp; }

    inline double dMdt(double m, double H, double Hd) const
    {
        const double Q = (H + kAlpha * m) / a;
        double L, Lp;
        if (std::abs(Q) < 1.0e-3) { L = Q / 3.0; Lp = 1.0 / 3.0; }
        else
        {
            const double ct = 1.0 / std::tanh(Q);
            L = ct - 1.0 / Q;
            Lp = 1.0 / (Q * Q) - ct * ct + 1.0;
        }
        const double mDiff = Ms * L - m;
        const double delta = Hd >= 0.0 ? 1.0 : -1.0;
        const double deltaM = (delta > 0.0) == (mDiff > 0.0) ? 1.0 : 0.0;
        double den1 = nc * delta * kK - kAlpha * mDiff;
        if (std::abs(den1) < 1.0e-9) den1 = den1 < 0 ? -1.0e-9 : 1.0e-9;
        const double t1 = (nc * deltaM * mDiff / den1) * Hd;
        const double t2 = c * MsOa * Hd * Lp;
        double den = 1.0 - c * MsOaTAlpha * Lp;
        if (std::abs(den) < 1.0e-6) den = 1.0e-6;
        return (t1 + t2) / den;
    }

    double Ms = 1.25, a = 0.4, c = 0.7, nc = 0.3, MsOa = 3.0, MsOaTAlpha = 0.0048, limit = 2.0;
    double T = 1.0 / 48000.0;
    double M = 0, Hp = 0, Hdp = 0;
    bool primed = false;
};
} // namespace analog
