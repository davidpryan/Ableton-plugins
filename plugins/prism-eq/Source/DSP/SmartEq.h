#pragma once
// Smart curve generation (profile/genre targets), EQ match, group unmasking, curve-bank fitting and
// band suggestions. Pure DSP / statistics - no JUCE, no machine learning model: the "AI" is a transparent
// target-curve comparison (documented in the README).
#include "Analyzer.h"
#include <functional>
#include <vector>
#include <string>

namespace prism
{
struct ProfileDef
{
    const char* name;
    std::vector<std::pair<float, float>> anchors;   // (Hz, dB) relative to the 1 kHz band
    float maxBoost, maxCut;
};

inline const std::vector<ProfileDef>& profiles()
{
    static const std::vector<ProfileDef> p = {
        { "Full Mix",     { {20,-30},{30,-12},{50,-3},{80,1},{150,2},{300,1},{600,0},{1000,0},{2000,-2.5},{4000,-5.5},{8000,-10},{12000,-14},{16000,-20},{20000,-30} }, 4.f, 6.f },
        { "Lead Vocal",   { {20,-60},{60,-40},{100,-24},{150,-12},{250,-4},{400,-1},{800,0},{1000,0},{2000,0.5},{3500,1},{5000,-1.5},{8000,-8},{12000,-14},{16000,-24},{20000,-36} }, 6.f, 8.f },
        { "Backing Vocal",{ {20,-60},{80,-40},{150,-18},{300,-6},{600,-1},{1000,0},{2500,0},{5000,-3},{8000,-10},{14000,-22},{20000,-40} }, 5.f, 8.f },
        { "Kick",         { {20,-14},{40,-1},{60,2},{80,1},{120,-3},{200,-9},{400,-15},{1000,-19},{2500,-14},{4000,-14},{8000,-26},{20000,-50} }, 6.f, 8.f },
        { "Snare",        { {20,-60},{60,-30},{100,-10},{180,0},{250,-1},{500,-5},{1000,-8},{2500,-6},{5000,-6},{8000,-10},{12000,-16},{20000,-35} }, 6.f, 8.f },
        { "Hi-Hats / Cymbals", { {20,-80},{200,-45},{600,-30},{1500,-18},{3000,-10},{6000,-3},{9000,0},{12000,-2},{16000,-8},{20000,-20} }, 5.f, 8.f },
        { "Drum Bus",     { {20,-24},{40,-6},{70,0},{120,-1},{250,-3},{500,-6},{1000,-8},{2500,-8},{5000,-9},{10000,-14},{16000,-22},{20000,-34} }, 5.f, 6.f },
        { "Bass",         { {20,-12},{35,-2},{60,2},{100,2},{160,0},{300,-5},{600,-12},{1200,-19},{2500,-27},{5000,-38},{20000,-60} }, 6.f, 8.f },
        { "Electric Guitar", { {20,-60},{60,-34},{100,-14},{200,-3},{400,0},{800,0},{1500,-0.5},{3000,-2},{5000,-6},{8000,-14},{12000,-24},{20000,-45} }, 6.f, 8.f },
        { "Acoustic Guitar", { {20,-60},{70,-30},{120,-8},{250,0},{500,-1},{1000,-1.5},{2500,-3},{5000,-6},{8000,-10},{12000,-16},{20000,-34} }, 6.f, 8.f },
        { "Piano / Keys", { {20,-40},{40,-18},{80,-4},{200,1},{500,0},{1000,-1.5},{2500,-5},{5000,-9},{8000,-14},{14000,-22},{20000,-40} }, 5.f, 7.f },
        { "Synth Lead",   { {20,-60},{80,-30},{200,-8},{500,-2},{1000,0},{2000,0},{4000,-2},{8000,-7},{12000,-12},{20000,-30} }, 6.f, 8.f },
        { "Pad / Strings",{ {20,-50},{60,-24},{150,-4},{300,0},{600,0},{1200,-2},{2500,-5},{5000,-9},{9000,-15},{14000,-24},{20000,-40} }, 5.f, 8.f },
        { "Master",       { {20,-26},{35,-8},{60,-1},{100,1},{200,1},{400,0},{800,0},{1000,0},{2000,-2},{4000,-4.5},{8000,-8.5},{12000,-12.5},{16000,-18},{20000,-28} }, 3.f, 4.f },
    };
    return p;
}

inline const std::vector<ProfileDef>& genres()
{
    static const std::vector<ProfileDef> g = {
        { "Neutral",    { {20,0},{20000,0} }, 0, 0 },
        { "Pop",        { {20,0},{80,0.5},{300,0},{3000,1},{6000,0.5},{12000,2},{20000,2} }, 0, 0 },
        { "Rock",       { {20,0},{100,1.5},{400,-1},{800,-0.5},{3000,1.5},{8000,1},{20000,0} }, 0, 0 },
        { "Hip-Hop",    { {20,1},{60,3},{120,1.5},{400,-1},{3000,0.5},{10000,1.5},{20000,0} }, 0, 0 },
        { "Electronic", { {20,1},{50,2.5},{200,0},{1000,-0.5},{4000,0.5},{10000,2.5},{20000,2} }, 0, 0 },
        { "Jazz / Acoustic", { {20,0},{150,1},{500,0.5},{3000,-0.5},{8000,-1.5},{14000,-3},{20000,-4} }, 0, 0 },
        { "Lo-Fi / Vintage", { {20,-3},{40,-3},{120,1},{500,1},{3000,0},{6000,-4},{10000,-9},{20000,-14} }, 0, 0 },
    };
    return g;
}

inline double interpAnchors (const std::vector<std::pair<float, float>>& a, double f)
{
    if (f <= a.front().first) return a.front().second;
    if (f >= a.back().first) return a.back().second;
    for (size_t i = 1; i < a.size(); ++i)
        if (f <= a[i].first)
        {
            const double t = std::log (f / a[i - 1].first) / std::log ((double) a[i].first / a[i - 1].first);
            return a[i - 1].second + t * (a[i].second - a[i - 1].second);
        }
    return a.back().second;
}

// Targets are expressed in "band energy per 1/6 octave" units (what AnalyzerCore::getLearned returns).
inline double targetDb (int profile, int genre, double f)
{
    const auto& P = profiles()[(size_t) std::clamp (profile, 0, (int) profiles().size() - 1)];
    const auto& G = genres()[(size_t) std::clamp (genre, 0, (int) genres().size() - 1)];
    return interpAnchors (P.anchors, f) + interpAnchors (G.anchors, f);
}

inline void smoothBands (double* x, int n, int passes = 2)
{
    std::vector<double> t ((size_t) n);
    for (int p = 0; p < passes; ++p)
    {
        for (int i = 0; i < n; ++i)
        {
            const double a = x[std::max (0, i - 1)], b = x[i], c = x[std::min (n - 1, i + 1)];
            t[(size_t) i] = 0.25 * a + 0.5 * b + 0.25 * c;
        }
        for (int i = 0; i < n; ++i) x[i] = t[(size_t) i];
    }
}

struct SmartSettings
{
    int profile = 0, genre = 0;
    float amount = 1.f;          // 0..1.5
    bool group = false;          // unmask against other instances
    float unmask = 0.6f;
};

// measured: learned band spectrum (dB). Returns the correction curve (dB per learn band), already limited.
inline void smartCorrection (const float* measured, const SmartSettings& s, double* out,
                             const std::vector<const float*>& higherPriority = {})
{
    const auto& P = profiles()[(size_t) std::clamp (s.profile, 0, (int) profiles().size() - 1)];
    double diff[kLearnBands];
    double mx = -1e9;
    for (int b = 0; b < kLearnBands; ++b) mx = std::max (mx, (double) measured[b]);
    double mean = 0.0; int cnt = 0;
    for (int b = 0; b < kLearnBands; ++b)
    {
        const double f = learnCenter (b);
        diff[b] = targetDb (s.profile, s.genre, f) - measured[b];
        if (f >= 200.0 && f <= 6000.0) { mean += diff[b]; ++cnt; }
    }
    mean /= std::max (1, cnt);
    for (int b = 0; b < kLearnBands; ++b)
    {
        double c = diff[b] - mean;
        if (measured[b] < mx - 55.0) c = std::min (c, 0.0);      // don't boost what is basically silence/noise floor
        out[b] = c;
    }
    smoothBands (out, kLearnBands, 3);
    for (int b = 0; b < kLearnBands; ++b)
        out[b] = std::clamp (out[b], (double) -P.maxCut, (double) P.maxBoost);
    // group unmasking: duck self where a higher-priority instance is clearly louder (relative to each one's own level)
    if (s.group && ! higherPriority.empty())
    {
        double selfMx = mx;
        for (const float* o : higherPriority)
        {
            double omx = -1e9; for (int b = 0; b < kLearnBands; ++b) omx = std::max (omx, (double) o[b]);
            for (int b = 0; b < kLearnBands; ++b)
            {
                const double rel = (o[b] - omx) - (measured[b] - selfMx);   // >0: other is relatively stronger here
                if (o[b] > omx - 40.0 && measured[b] > selfMx - 40.0)
                    out[b] -= std::clamp (rel * 0.5 + 2.0, 0.0, 5.0) * s.unmask;
            }
        }
        smoothBands (out, kLearnBands, 1);
        for (int b = 0; b < kLearnBands; ++b) out[b] = std::clamp (out[b], (double) -P.maxCut - 3.0, (double) P.maxBoost);
    }
    for (int b = 0; b < kLearnBands; ++b) out[b] *= s.amount;
}

// EQ match: curve that moves `source` toward `reference` (both band spectra in dB).
inline void matchCurve (const float* source, const float* reference, float amount, float smoothing, double* out)
{
    double mean = 0.0; int cnt = 0;
    double d[kLearnBands];
    for (int b = 0; b < kLearnBands; ++b)
    {
        d[b] = (double) reference[b] - source[b];
        const double f = learnCenter (b);
        if (f >= 150.0 && f <= 8000.0) { mean += d[b]; ++cnt; }
    }
    mean /= std::max (1, cnt);
    for (int b = 0; b < kLearnBands; ++b) out[b] = d[b] - mean;
    smoothBands (out, kLearnBands, 1 + (int) std::round (smoothing * 6.f));
    for (int b = 0; b < kLearnBands; ++b) out[b] = std::clamp (out[b] * amount, -18.0, 18.0);
}

inline double curveAt (const double* bands, double f)     // linear interpolation on the learn grid (in log f)
{
    double pos = std::log (f / 20.0) / std::log (1000.0) * kLearnBands - 0.5;
    pos = std::clamp (pos, 0.0, (double) kLearnBands - 1.0001);
    const int i = (int) pos; const double t = pos - i;
    return bands[i] * (1.0 - t) + bands[i + 1] * t;
}

// Least-squares fit of `nb` fixed-frequency bells (centres, Q) to a target curve (dB vs frequency).
inline void fitBank (const std::function<double (int)>& centre, int nb, double q, const std::function<double (double)>& target,
                     float* gainsOut, double maxAbs)
{
    constexpr int G = 160;
    std::vector<double> fi (G), t (G);
    for (int i = 0; i < G; ++i) { fi[(size_t) i] = 20.0 * std::pow (1000.0, i / (double) (G - 1)); t[(size_t) i] = target (fi[(size_t) i]); }
    std::vector<double> A ((size_t) G * nb);
    for (int j = 0; j < nb; ++j)
    {
        BandParams b; b.on = true; b.type = BandType::Bell; b.freq = (float) centre (j); b.q = (float) q;
        const SectionList L = designBand (b, 6.0);
        for (int i = 0; i < G; ++i) A[(size_t) (i * nb + j)] = listMagDb (L, fi[(size_t) i], 48000.0, true) / 6.0;
    }
    std::vector<double> g ((size_t) nb, 0.0), res = t;
    for (int it = 0; it < 3; ++it)
    {
        std::vector<double> N ((size_t) nb * nb, 0.0), rhs ((size_t) nb, 0.0);
        for (int i = 0; i < G; ++i)
            for (int j = 0; j < nb; ++j)
            {
                rhs[(size_t) j] += A[(size_t) (i * nb + j)] * res[(size_t) i];
                for (int k = 0; k < nb; ++k) N[(size_t) (j * nb + k)] += A[(size_t) (i * nb + j)] * A[(size_t) (i * nb + k)];
            }
        for (int j = 0; j < nb; ++j) N[(size_t) (j * nb + j)] += 0.15;
        // Cholesky solve
        std::vector<double> Lc ((size_t) nb * nb, 0.0);
        for (int i = 0; i < nb; ++i)
            for (int j = 0; j <= i; ++j)
            {
                double s = N[(size_t) (i * nb + j)];
                for (int k = 0; k < j; ++k) s -= Lc[(size_t) (i * nb + k)] * Lc[(size_t) (j * nb + k)];
                Lc[(size_t) (i * nb + j)] = (i == j) ? std::sqrt (std::max (1e-9, s)) : s / Lc[(size_t) (j * nb + j)];
            }
        std::vector<double> y ((size_t) nb), x ((size_t) nb);
        for (int i = 0; i < nb; ++i) { double s = rhs[(size_t) i]; for (int k = 0; k < i; ++k) s -= Lc[(size_t) (i * nb + k)] * y[(size_t) k]; y[(size_t) i] = s / Lc[(size_t) (i * nb + i)]; }
        for (int i = nb - 1; i >= 0; --i) { double s = y[(size_t) i]; for (int k = i + 1; k < nb; ++k) s -= Lc[(size_t) (k * nb + i)] * x[(size_t) k]; x[(size_t) i] = s / Lc[(size_t) (i * nb + i)]; }
        for (int j = 0; j < nb; ++j) g[(size_t) j] = std::clamp (g[(size_t) j] + 0.9 * x[(size_t) j] * 6.0 / 6.0, -maxAbs, maxAbs);
        // exact residual with gain-dependent bell shapes
        for (int i = 0; i < G; ++i) res[(size_t) i] = t[(size_t) i];
        for (int j = 0; j < nb; ++j)
        {
            if (std::fabs (g[(size_t) j]) < 0.01) continue;
            BandParams b; b.on = true; b.type = BandType::Bell; b.freq = (float) centre (j); b.q = (float) q;
            const SectionList L = designBand (b, g[(size_t) j]);
            for (int i = 0; i < G; ++i) res[(size_t) i] -= listMagDb (L, fi[(size_t) i], 48000.0, true);
        }
    }
    for (int j = 0; j < nb; ++j) gainsOut[j] = (float) g[(size_t) j];
}

// Greedy "AI suggestion": turn a correction curve into up to maxBands editable bands.
inline std::vector<BandParams> suggestBands (const double* corr, int maxBands = 6, double minDb = 1.2)
{
    constexpr int G = 200;
    std::vector<double> f (G), R (G);
    for (int i = 0; i < G; ++i) { f[(size_t) i] = 20.0 * std::pow (1000.0, i / (double) (G - 1)); R[(size_t) i] = curveAt (corr, f[(size_t) i]); }
    std::vector<BandParams> out;
    // rumble / sub clean-up
    if (curveAt (corr, 28.0) < -5.0)
    {
        BandParams b; b.on = true; b.type = BandType::LowCut; b.slope = 3; b.q = 0.7071f; b.freq = 30.f;
        for (int i = 0; i < G; ++i) if (f[(size_t) i] > 25.0 && R[(size_t) i] > -3.0) { b.freq = (float) f[(size_t) i]; break; }
        b.freq = std::clamp (b.freq, 20.f, 120.f);
        out.push_back (b);
        for (int i = 0; i < G; ++i)
        {
            BandParams t = b; const SectionList L = designBand (t, 0.0);
            R[(size_t) i] -= listMagDb (L, f[(size_t) i], 48000.0, true);
        }
    }
    while ((int) out.size() < maxBands)
    {
        int ib = 0;
        for (int i = 0; i < G; ++i) if (std::fabs (R[(size_t) i]) > std::fabs (R[(size_t) ib])) ib = i;
        const double peak = R[(size_t) ib];
        if (std::fabs (peak) < minDb) break;
        int lo = ib, hi = ib;
        while (lo > 0 && std::fabs (R[(size_t) lo]) > std::fabs (peak) * 0.5 && R[(size_t) lo] * peak > 0) --lo;
        while (hi < G - 1 && std::fabs (R[(size_t) hi]) > std::fabs (peak) * 0.5 && R[(size_t) hi] * peak > 0) ++hi;
        double bw = std::log2 (f[(size_t) hi] / f[(size_t) lo]);          // octaves at half height
        bw = std::clamp (bw, 0.25, 6.0);
        const double q = std::clamp (std::sqrt (std::pow (2.0, bw)) / (std::pow (2.0, bw) - 1.0), 0.35, 6.0);
        BandParams b; b.on = true; b.type = BandType::Bell; b.freq = (float) f[(size_t) ib]; b.q = (float) q;
        b.gainDb = (float) std::clamp (peak * 0.95, -9.0, 9.0);
        out.push_back (b);
        const SectionList L = designBand (b, b.gainDb);
        for (int i = 0; i < G; ++i) R[(size_t) i] -= listMagDb (L, f[(size_t) i], 48000.0, true);
    }
    return out;
}
} // namespace prism
