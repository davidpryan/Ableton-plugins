#pragma once
// Masking map: which parts of this instance's spectrum are covered by the other instances in the session.
// Pure maths on the 1/6-octave short-term spectra the registry already shares. No JUCE.
#include "Analyzer.h"
#include "BandDesign.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace prism
{
struct MaskOther
{
    std::array<float, kLearnBands> level;     // dB per learn band
    int priority = 2;                         // 1..5
};

// mask[b] in 0..1: 0 = clear, 1 = the others are at least 12 dB above this signal after spreading.
// Spreading is asymmetric like auditory masking: a masker spreads further upward in frequency than downward.
inline void computeMaskingMap (const float* own, int ownPriority, const std::vector<MaskOther>& others, float* mask)
{
    for (int b = 0; b < kLearnBands; ++b) mask[b] = 0.f;
    if (others.empty()) return;
    constexpr double floorDb = -85.0, upSlope = 5.0, downSlope = 12.0, prioDb = 3.0;
    double pw[kLearnBands] = {};
    for (auto& o : others)
    {
        const double adj = (o.priority - ownPriority) * prioDb;
        for (int b = 0; b < kLearnBands; ++b)
        {
            double best = -300.0;
            for (int k = 0; k < kLearnBands; ++k)
            {
                const double lv = o.level[(size_t) k];
                if (lv < floorDb) continue;
                const int dist = b - k;       // dist > 0: masker below the victim in frequency
                const double s = lv - (dist >= 0 ? upSlope * dist : downSlope * -dist);
                best = std::max (best, s);
            }
            if (best > -200.0) pw[b] += std::pow (10.0, (best + adj) / 10.0);
        }
    }
    for (int b = 0; b < kLearnBands; ++b)
    {
        if (own[b] < floorDb || pw[b] <= 0.0) continue;
        const double e = 10.0 * std::log10 (pw[b]) - own[b];
        mask[b] = (float) std::clamp ((e + 6.0) / 18.0, 0.0, 1.0);
    }
}

// Turn the map into up to maxBands bell cuts (written into free band slots by the processor).
inline std::vector<BandParams> suggestMaskCuts (const float* mask, int maxBands, double depthDb, double minMask = 0.3)
{
    std::vector<BandParams> out;
    std::array<float, kLearnBands> m;
    for (int b = 0; b < kLearnBands; ++b) m[(size_t) b] = mask[b];
    for (int n = 0; n < maxBands; ++n)
    {
        int pk = 0;
        for (int b = 1; b < kLearnBands; ++b) if (m[(size_t) b] > m[(size_t) pk]) pk = b;
        const float peak = m[(size_t) pk];
        if (peak < minMask) break;
        int lo = pk, hi = pk;
        while (lo > 0 && m[(size_t) (lo - 1)] > peak * 0.5f) --lo;
        while (hi < kLearnBands - 1 && m[(size_t) (hi + 1)] > peak * 0.5f) ++hi;
        const double fLo = learnEdge (lo), fHi = learnEdge (hi + 1), fc = std::sqrt (fLo * fHi);
        BandParams bp; bp.on = true; bp.type = BandType::Bell;
        bp.freq = (float) fc; bp.gainDb = (float) (-depthDb * peak);
        bp.q = (float) std::clamp (fc / std::max (1.0, fHi - fLo), 0.5, 8.0);
        out.push_back (bp);
        for (int b = std::max (0, lo - 1); b <= std::min (kLearnBands - 1, hi + 1); ++b) m[(size_t) b] = 0.f;
    }
    return out;
}
} // namespace prism
