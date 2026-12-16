#pragma once
// JUCE-free sample model + analysis for Vocal Slicer: onset slicing, beat slicing, pitch tracking.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace vs
{
constexpr int kMaxSlices = 64;      // keys C1 (36) up to 99
constexpr int kSliceBaseNote = 36;  // C1 (C2 in the Ableton naming convention where middle C = C3)
constexpr int kMaxSampleSeconds = 180;

struct Slice
{
    int start = 0, end = 0;          // sample indices [start, end)
    float fadeInMs = 1.5f;
    float fadeOutMs = 4.0f;
};

struct SampleData
{
    std::vector<float> ch[2];        // left / right (right empty when mono)
    int numCh = 1;
    double sr = 44100.0;
    std::string name;
    bool isDemo = false;

    std::vector<float> mono;         // mixdown used for analysis and peak snapping
    std::vector<float> period;       // pitch track in samples per period; 0 = unvoiced
    int pitchHop = 256;              // samples between pitch-track frames

    int size() const { return (int) mono.size(); }
    const float* chan (int c) const { return ch[numCh > 1 ? c : 0].data(); }

    // Pitch period (samples) around a source position, or 0 when unvoiced there.
    float periodAt (double pos) const
    {
        if (period.empty()) return 0.f;
        const int n = (int) period.size();
        int i = (int) (pos / pitchHop); i = i < 0 ? 0 : (i >= n ? n - 1 : i);
        if (period[(size_t) i] > 0.f) return period[(size_t) i];
        for (int k = 1; k <= 2; ++k)
        {
            if (i - k >= 0 && period[(size_t) (i - k)] > 0.f) return period[(size_t) (i - k)];
            if (i + k < n && period[(size_t) (i + k)] > 0.f) return period[(size_t) (i + k)];
        }
        return 0.f;
    }
};

struct Model
{
    std::shared_ptr<const SampleData> audio;
    std::vector<Slice> slices;
};

// ---------------------------------------------------------------------------------------------
inline void buildMono (SampleData& d)
{
    const size_t n = d.ch[0].size();
    d.mono.resize (n);
    if (d.numCh > 1 && d.ch[1].size() == n)
        for (size_t i = 0; i < n; ++i) d.mono[i] = 0.5f * (d.ch[0][i] + d.ch[1][i]);
    else
        d.mono = d.ch[0];
}

// Normalised autocorrelation of x[s .. s+N) against itself shifted by lag; x outside [0,n) counts as 0.
inline float nccf (const float* x, int n, int s, int N, int lag)
{
    double num = 0, e0 = 0, e1 = 0;
    for (int i = 0; i < N; ++i)
    {
        const int a = s + i, b = a + lag;
        const float va = (a >= 0 && a < n) ? x[a] : 0.f, vb = (b >= 0 && b < n) ? x[b] : 0.f;
        num += (double) va * vb; e0 += (double) va * va; e1 += (double) vb * vb;
    }
    const double d = std::sqrt (e0 * e1);
    return d > 1e-12 ? (float) (num / d) : 0.f;
}

// Fill d.period / d.pitchHop. Autocorrelation on a decimated copy, refined at full rate.
inline void trackPitch (SampleData& d, double fMin = 70.0, double fMax = 800.0)
{
    const int n = d.size();
    d.period.clear();
    if (n < 2048) { d.pitchHop = 256; return; }
    const int D = std::max (1, (int) std::lround (d.sr / 11025.0));
    const int nd = n / D;
    std::vector<float> xd ((size_t) nd);
    for (int i = 0; i < nd; ++i)
    {
        float a = 0; for (int k = 0; k < D; ++k) a += d.mono[(size_t) (i * D + k)];
        xd[(size_t) i] = a / (float) D;
    }
    const double srd = d.sr / D;
    const int hopd = 64, W = 384;
    d.pitchHop = hopd * D;
    const int lmin = std::max (2, (int) (srd / fMax)), lmax = std::min (W - 2, (int) (srd / fMin));
    const int frames = nd / hopd + 1;
    d.period.assign ((size_t) frames, 0.f);
    std::vector<float> cc ((size_t) lmax + 2);
    for (int f = 0; f < frames; ++f)
    {
        const int s = f * hopd - W / 2;
        double e = 0;
        for (int i = 0; i < W; ++i) { const int a = s + i; if (a >= 0 && a < nd) e += (double) xd[(size_t) a] * xd[(size_t) a]; }
        if (e / W < 1e-7) continue;                                  // about -70 dB: silence
        float best = 0;
        for (int L = lmin - 1; L <= lmax + 1; ++L) { cc[(size_t) L] = nccf (xd.data(), nd, s, W, L); }
        for (int L = lmin; L <= lmax; ++L)
            if (cc[(size_t) L] > cc[(size_t) L - 1] && cc[(size_t) L] >= cc[(size_t) L + 1]) best = std::max (best, cc[(size_t) L]);
        if (best < 0.55f) continue;
        int pick = -1;                                               // smallest lag within 85 % of the best peak
        for (int L = lmin; L <= lmax && pick < 0; ++L)
            if (cc[(size_t) L] > cc[(size_t) L - 1] && cc[(size_t) L] >= cc[(size_t) L + 1] && cc[(size_t) L] >= 0.85f * best) pick = L;
        if (pick < 0) continue;
        // refine at full rate around pick * D
        const int centre = pick * D, N = std::min (1024, std::max (256, 3 * centre));
        const int fs = f * hopd * D - N / 2;
        int bl = centre; float bv = -2;
        std::vector<float> fine;
        for (int L = centre - D - 1; L <= centre + D + 1; ++L) fine.push_back (nccf (d.mono.data(), n, fs, N, std::max (2, L)));
        for (size_t k = 0; k < fine.size(); ++k) if (fine[k] > bv) { bv = fine[k]; bl = centre - D - 1 + (int) k; }
        float pk = (float) bl;
        const int k = bl - (centre - D - 1);
        if (k > 0 && k + 1 < (int) fine.size())
        {
            const float a = fine[(size_t) k - 1], b = fine[(size_t) k], c = fine[(size_t) k + 1], den = a - 2 * b + c;
            if (std::abs (den) > 1e-9f) pk += 0.5f * (a - c) / den;
        }
        d.period[(size_t) f] = pk;
    }
    // 3-point median over voiced neighbours removes isolated octave jumps
    std::vector<float> m = d.period;
    for (size_t i = 1; i + 1 < d.period.size(); ++i)
        if (d.period[i] > 0 && d.period[i - 1] > 0 && d.period[i + 1] > 0)
        {
            float a = d.period[i - 1], b = d.period[i], c = d.period[i + 1];
            m[i] = std::max (std::min (a, b), std::min (std::max (a, b), c));
        }
    d.period = m;
}

// Median voiced pitch (Hz) inside a slice, or 0 when the slice has no voiced frames.
inline float slicePitchHz (const SampleData& d, const Slice& s)
{
    std::vector<float> v;
    const int f0 = std::max (0, s.start / d.pitchHop), f1 = std::min ((int) d.period.size() - 1, s.end / d.pitchHop);
    for (int f = f0; f <= f1; ++f) if (d.period[(size_t) f] > 0) v.push_back ((float) (d.sr / d.period[(size_t) f]));
    if (v.size() < 3) return 0.f;
    std::nth_element (v.begin(), v.begin() + (long) v.size() / 2, v.end());
    return v[v.size() / 2];
}

inline int snapToZeroCrossing (const std::vector<float>& x, int pos, int radius)
{
    const int n = (int) x.size();
    pos = std::max (0, std::min (n - 1, pos));
    int best = pos; float bv = std::abs (x[(size_t) pos]);
    for (int k = 1; k <= radius; ++k)
        for (int sgn = -1; sgn <= 1; sgn += 2)
        {
            const int p = pos + sgn * k;
            if (p < 0 || p + 1 >= n) continue;
            const bool cross = (x[(size_t) p] <= 0) != (x[(size_t) p + 1] <= 0);
            const float v = std::abs (x[(size_t) p]);
            if ((cross && v < bv) || (v < bv * 0.5f)) { bv = v; best = p; }
        }
    return best;
}

// Transient detection: energy rise (dB) over the recent floor. sensitivity 0..1 (1 = most slices).
inline std::vector<int> detectOnsets (const std::vector<float>& x, double sr, float sensitivity, int minGapMs = 70)
{
    std::vector<int> out;
    const int n = (int) x.size();
    const int hop = std::max (1, (int) (sr * 0.004)), win = hop * 2;
    const int nf = n / hop - 1;
    if (nf < 16) { out.push_back (0); return out; }
    std::vector<float> db ((size_t) nf);
    float peakDb = -200.f;
    for (int f = 0; f < nf; ++f)
    {
        double ex = 0, ey = 0;
        for (int i = 0; i < win; ++i)
        {
            const int p = f * hop + i;
            const float v = x[(size_t) p], dv = v - (p > 0 ? 0.95f * x[(size_t) p - 1] : 0.f);
            ex += (double) v * v; ey += (double) dv * dv;
        }
        db[(size_t) f] = 10.f * std::log10 ((float) ((ex + ey) / win) + 1e-10f);
        peakDb = std::max (peakDb, db[(size_t) f]);
    }
    const float floorDb = peakDb - 42.f;
    const float thr = 3.5f + (1.f - std::max (0.f, std::min (1.f, sensitivity))) * 11.f;
    const int gap = std::max (1, minGapMs * (int) sr / 1000 / hop);

    int first = 0;
    while (first < nf && db[(size_t) first] < floorDb + 6.f) ++first;       // signal start
    out.push_back (first * hop);
    int f = first + gap;
    while (f < nf - 2)
    {
        float ref = 0, mx = -200.f; int cnt = 0;
        for (int k = std::max (0, f - 12); k <= f - 3; ++k) { ref += db[(size_t) k]; mx = std::max (mx, db[(size_t) k]); ++cnt; }
        ref = cnt ? 0.5f * (ref / cnt + mx) : -200.f;      // between the recent mean and peak: a dip inside a note is not an onset
        const float peak = std::max ({ db[(size_t) f], db[(size_t) f + 1], db[(size_t) f + 2] });
        if (peak - ref > thr && peak > floorDb)
        {
            int st = f;                                  // walk back to where the rise began
            while (st > 0 && f - st < 10 && db[(size_t) st - 1] < db[(size_t) st] - 1.0f) --st;
            if (st * hop - out.back() >= gap * hop) { out.push_back (st * hop); f = st + gap; continue; }
        }
        ++f;
    }
    for (auto& p : out) p = snapToZeroCrossing (x, p, (int) (sr * 0.002));
    std::sort (out.begin(), out.end());
    out.erase (std::unique (out.begin(), out.end()), out.end());
    if ((int) out.size() > kMaxSlices) out.resize (kMaxSlices);
    return out;
}

inline std::vector<int> beatMarkers (const std::vector<float>& x, double sr, int divisions)
{
    std::vector<int> out;
    const int n = (int) x.size();
    divisions = std::max (1, std::min (kMaxSlices, divisions));
    for (int i = 0; i < divisions; ++i)
        out.push_back (i == 0 ? 0 : snapToZeroCrossing (x, (int) ((double) n * i / divisions), (int) (sr * 0.002)));
    return out;
}

inline std::vector<Slice> slicesFromMarkers (const std::vector<int>& m, int n)
{
    std::vector<Slice> s;
    for (size_t i = 0; i < m.size() && (int) i < kMaxSlices; ++i)
    {
        Slice sl; sl.start = m[i]; sl.end = i + 1 < m.size() ? m[i + 1] : n;
        if (sl.end - sl.start >= 32) s.push_back (sl);
    }
    return s;
}

inline Slice sanitise (Slice s, int n)
{
    s.start = std::max (0, std::min (n - 2, s.start));
    s.end = std::max (s.start + 2, std::min (n, s.end));
    s.fadeInMs = std::max (0.f, std::min (500.f, s.fadeInMs));
    s.fadeOutMs = std::max (0.f, std::min (500.f, s.fadeOutMs));
    return s;
}
} // namespace vs
