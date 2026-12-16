#pragma once
// Total magnitude response of a parameter set (used by the graph, the registry export and tests).
#include "EngineTypes.h"

namespace prism
{
// gains: effective per-slot gains in dB (kSlots entries; includes EQ gain scale and dynamics)
inline double slotResponseDb (const BandParams& b, double gainDb, double f, int phase, double fs)
{
    if (! b.on) return 0.0;
    if (typeHasGain (b.type) && std::fabs (gainDb) < 0.004) return 0.0;
    const SectionList L = designBand (b, gainDb);
    const bool analog = phase != PhaseZero;
    if (phase >= PhaseLinLow && L.brickwall)
    {
        const double x = std::log2 (f / std::max (1.0, (double) b.freq)), w = 1.0 / 14.0;
        double a;
        if (b.type == BandType::LowCut) a = x >= 0 ? 1.0 : (x <= -w ? 0.0 : 0.5 * (1.0 + std::cos (kPi * (-x) / w)));
        else                            a = x <= 0 ? 1.0 : (x >= w ? 0.0 : 0.5 * (1.0 + std::cos (kPi * x / w)));
        return 20.0 * std::log10 (std::max (1e-6, a));
    }
    return listMagDb (L, f, (phase == PhaseNatural && fs < 90000.0) ? fs * 2.0 : fs, analog);
}

inline double totalResponseDb (const EngineParams& p, const float* gains, double f, double fs, bool includeCurves = true)
{
    double db = 0.0;
    for (int s = 0; s < (includeCurves ? kSlots : kBands); ++s)
    {
        const BandParams b = s < kBands ? p.bands[s] : curveSlot (s - kBands);
        db += slotResponseDb (b, gains[s], f, p.phase, fs);
    }
    return db;
}
} // namespace prism
