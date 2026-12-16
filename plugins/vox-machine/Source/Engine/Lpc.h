#pragma once
// Linear prediction helpers: windowed autocorrelation and Levinson-Durbin recursion.
// Convention: A(z) = 1 + sum_{i=1..p} a[i] z^-i, so the predictor error is e[n] = x[n] + sum a[i] x[n-i].

#include <cmath>
#include <vector>

namespace vm::dsp
{
// r[0..order] of frame x[0..len-1] (already windowed). Applies a small lag window and white-noise
// correction so the recursion stays well conditioned on pure tones and near-silence.
inline void autocorrelate (const float* x, int len, int order, double* r, double sampleRate)
{
    for (int lag = 0; lag <= order; ++lag)
    {
        double s = 0;
        for (int n = lag; n < len; ++n) s += (double) x[n] * (double) x[n - lag];
        r[lag] = s;
    }
    r[0] *= 1.0001;
    const double bw = 2.0 * 3.141592653589793 * 60.0 / sampleRate; // ~60 Hz Gaussian lag window
    for (int lag = 1; lag <= order; ++lag)
        r[lag] *= std::exp (-0.5 * (bw * lag) * (bw * lag));
}

// Returns the final prediction error energy (same units as r[0]); fills a[0..order] (a[0] = 1)
// and reflection coefficients k[1..order]. Returns 0 for a silent frame.
inline double levinson (const double* r, int order, double* a, double* k, double* tmp)
{
    for (int i = 0; i <= order; ++i) { a[i] = 0; k[i] = 0; }
    a[0] = 1;
    if (r[0] <= 1.0e-12) return 0.0;
    double err = r[0];
    for (int m = 1; m <= order; ++m)
    {
        double acc = r[m];
        for (int i = 1; i < m; ++i) acc += a[i] * r[m - i];
        double km = -acc / err;
        if (km > 0.9995) km = 0.9995;
        if (km < -0.9995) km = -0.9995;
        k[m] = km;
        for (int i = 0; i <= m; ++i) tmp[i] = a[i];
        for (int i = 1; i < m; ++i) a[i] = tmp[i] + km * tmp[m - i];
        a[m] = km;
        err *= (1.0 - km * km);
        if (err <= 1.0e-15) { err = 1.0e-15; break; }
    }
    return err;
}
} // namespace vm::dsp
