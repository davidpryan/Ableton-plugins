// Passive three-knob guitar-amp tone stack (the classic bass/mid/treble network), after
// D. T. Yeh and J. O. Smith, "Discretization of the '59 Fender Bassman Tone Stack" (DAFx 2006).
// The continuous-time transfer function is 3rd order; it is discretised with the bilinear transform.
// Pure C++.
#pragma once
#include "Dsp.h"

namespace sa
{
struct ToneStackComponents
{
    double R1, R2, R3, R4, C1, C2, C3;
};

// component values for the classic stack layouts
inline ToneStackComponents toneStackFender() { return { 250e3, 1e6, 25e3, 56e3, 250e-12, 20e-9, 20e-9 }; }    // tweed / Bassman
inline ToneStackComponents toneStackBlackface() { return { 250e3, 250e3, 10e3, 100e3, 250e-12, 100e-9, 47e-9 }; }
inline ToneStackComponents toneStackMarshall() { return { 220e3, 1e6, 22e3, 33e3, 470e-12, 22e-9, 22e-9 }; }
inline ToneStackComponents toneStackVox() { return { 1e6, 1e6, 10e3, 100e3, 50e-12, 22e-9, 22e-9 }; }
inline ToneStackComponents toneStackBass() { return { 250e3, 1e6, 25e3, 47e3, 500e-12, 47e-9, 22e-9 }; }

class ToneStack
{
public:
    void setComponents(const ToneStackComponents& c) { comp = c; }

    // bass, mid, treble in 0..1 (knob positions)
    void update(double fs, double bass, double mid, double treble)
    {
        const double t = clampd(treble), m = clampd(mid);
        const double l = std::exp((clampd(bass) - 1.0) * 3.4); // log-taper bass pot
        const double R1 = comp.R1, R2 = comp.R2, R3 = comp.R3, R4 = comp.R4, C1 = comp.C1, C2 = comp.C2, C3 = comp.C3;

        const double b1 = t * C1 * R1 + m * C3 * R3 + l * (C1 * R2 + C2 * R2) + (C1 * R3 + C2 * R3);
        const double b2 = t * (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4) - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                        + m * (C1 * C3 * R1 * R3 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                        + l * (C1 * C2 * R1 * R2 + C1 * C2 * R2 * R4 + C1 * C3 * R2 * R4)
                        + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
                        + (C1 * C2 * R1 * R3 + C1 * C2 * R3 * R4 + C1 * C3 * R3 * R4);
        const double b3 = l * m * (C1 * C2 * C3 * R1 * R2 * R3 + C1 * C2 * C3 * R2 * R3 * R4)
                        - m * m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
                        + m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
                        + t * C1 * C2 * C3 * R1 * R3 * R4 - t * m * C1 * C2 * C3 * R1 * R3 * R4
                        + t * l * C1 * C2 * C3 * R1 * R2 * R4;
        const double a0 = 1.0;
        const double a1 = (C1 * R1 + C1 * R3 + C2 * R3 + C2 * R4 + C3 * R4) + m * C3 * R3 + l * (C1 * R2 + C2 * R2);
        const double a2 = m * (C1 * C3 * R1 * R3 - C2 * C3 * R3 * R4 + C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                        + l * m * (C1 * C3 * R2 * R3 + C2 * C3 * R2 * R3)
                        - m * m * (C1 * C3 * R3 * R3 + C2 * C3 * R3 * R3)
                        + l * (C1 * C2 * R2 * R4 + C1 * C2 * R1 * R2 + C1 * C3 * R2 * R4 + C2 * C3 * R2 * R4)
                        + (C1 * C2 * R1 * R4 + C1 * C3 * R1 * R4 + C1 * C2 * R3 * R4 + C1 * C2 * R1 * R3 + C1 * C3 * R3 * R4 + C2 * C3 * R3 * R4);
        const double a3 = l * m * (C1 * C2 * C3 * R1 * R2 * R3 + C1 * C2 * C3 * R2 * R3 * R4)
                        - m * m * (C1 * C2 * C3 * R1 * R3 * R3 + C1 * C2 * C3 * R3 * R3 * R4)
                        + m * (C1 * C2 * C3 * R3 * R3 * R4 + C1 * C2 * C3 * R1 * R3 * R3 - C1 * C2 * C3 * R1 * R3 * R4)
                        + l * C1 * C2 * C3 * R1 * R2 * R4 + C1 * C2 * C3 * R1 * R3 * R4;

        // bilinear transform, s = c (1 - z^-1) / (1 + z^-1)
        const double c = 2.0 * fs;
        const double c2 = c * c, c3 = c2 * c;
        const double B0 = -b1 * c - b2 * c2 - b3 * c3;
        const double B1 = -b1 * c + b2 * c2 + 3 * b3 * c3;
        const double B2 = b1 * c + b2 * c2 - 3 * b3 * c3;
        const double B3 = b1 * c - b2 * c2 + b3 * c3;
        const double A0 = -a0 - a1 * c - a2 * c2 - a3 * c3;
        const double A1 = -3 * a0 - a1 * c + a2 * c2 + 3 * a3 * c3;
        const double A2 = -3 * a0 + a1 * c + a2 * c2 - 3 * a3 * c3;
        const double A3 = -a0 + a1 * c - a2 * c2 + a3 * c3;
        nb[0] = B0 / A0; nb[1] = B1 / A0; nb[2] = B2 / A0; nb[3] = B3 / A0;
        na[1] = A1 / A0; na[2] = A2 / A0; na[3] = A3 / A0;
    }

    void reset() { s[0] = s[1] = s[2] = 0; }

    inline float process(float xf)
    {
        const double x = xf;
        const double y = nb[0] * x + s[0];
        s[0] = nb[1] * x - na[1] * y + s[1];
        s[1] = nb[2] * x - na[2] * y + s[2];
        s[2] = nb[3] * x - na[3] * y;
        return (float) y;
    }

    double magnitude(double fs, double f) const
    {
        const std::complex<double> z = std::polar(1.0, -2 * kPi * f / fs);
        const auto num = nb[0] + nb[1] * z + nb[2] * z * z + nb[3] * z * z * z;
        const auto den = 1.0 + na[1] * z + na[2] * z * z + na[3] * z * z * z;
        return std::abs(num / den);
    }

private:
    static double clampd(double v) { return std::min(1.0, std::max(0.0, v)); }
    ToneStackComponents comp = toneStackFender();
    double nb[4] { 1, 0, 0, 0 }, na[4] { 1, 0, 0, 0 };
    double s[3] { 0, 0, 0 };
};
} // namespace sa
