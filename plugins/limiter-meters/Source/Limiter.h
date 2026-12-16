// Limiter and Meters - limiter DSP (JUCE-free so it can be unit tested on its own).
//
// Design: look-ahead, true-peak-aware brickwall limiter.
//   1. input gain (+ optional style soft-clip)
//   2. true-peak detector (windowed-sinc polyphase interpolator, 1x..32x) -> required gain per sample
//   3. channel linking of the required gain (transients)
//   4. sliding-window minimum over the look-ahead window -> guarantees the ceiling is met
//   5. dual-time-constant release smoother (program dependent when Auto is on), channel-linked release
//   6. cascaded box-car smoothing of the attack (1..3 stages, always inside the look-ahead window)
//   7. gain applied to the delayed audio; optional guard limiter, TPDF/noise-shaped dither
// Latency is constant (independent of the look-ahead setting) so Live's delay compensation never changes.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

namespace lm
{
inline float dbToLin (float db) { return std::pow (10.f, db * 0.05f); }
inline float linToDb (float x) { return 20.f * std::log10 (std::max (x, 1e-9f)); }

constexpr float kMaxLookaheadMs = 5.f;
constexpr int kDetK = 8;        // half-length of the interpolation kernel (detector delay in samples)

// ---------------------------------------------------------------- styles
struct StyleDef
{
    const char* name;
    const char* blurb;
    int stages;            // attack smoothing stages (more = softer, more transparent)
    float relFast;         // fast release multiplier (x Release)
    float relSlow;         // slow release multiplier
    float slowWeight;      // share of the slow envelope when Auto is on
    float clipDb;          // soft-clip headroom above the ceiling in dB (0 = none)
};

inline const std::array<StyleDef, 8>& styles()
{
    static const std::array<StyleDef, 8> s = { {
        { "Transparent", "Smooth attack and a slow, program-dependent release. Least audible limiting.",       3, 0.70f, 3.0f, 0.55f, 0.0f },
        { "Punchy",      "Fast single-stage attack and quick release. Keeps drums snappy.",                    1, 0.50f, 1.5f, 0.25f, 0.0f },
        { "Dynamic",     "Slow release that preserves the movement of the mix. Good for dynamic material.",    2, 0.50f, 4.0f, 0.65f, 0.0f },
        { "Allround",    "Balanced attack and release for most material.",                                     2, 0.60f, 2.0f, 0.40f, 0.0f },
        { "Aggressive",  "Fast release plus gentle soft-clipping of peaks. Maximum loudness, more colour.",    1, 0.35f, 1.2f, 0.20f, 1.5f },
        { "Bus",         "Slow, glue-like release with slight peak rounding. Suits mix-bus use.",              2, 0.80f, 5.0f, 0.70f, 0.5f },
        { "Safe",        "Three-stage attack, no clipping. Cleanest handling of dense or bass-heavy mixes.",   3, 1.00f, 2.5f, 0.50f, 0.0f },
        { "Modern",      "Tight, loud and clean-ish. Fast release with light clipping.",                       2, 0.40f, 2.5f, 0.30f, 1.0f },
    } };
    return s;
}

// ---------------------------------------------------------------- true-peak interpolator
// Windowed-sinc polyphase interpolator. Gives the inter-sample peaks between consecutive input samples.
class TruePeak
{
public:
    static constexpr int K = kDetK;
    static constexpr int N = 2 * K;       // taps per phase

    void setFactor (int f)
    {
        f = std::max (1, std::min (32, f));
        if (f == factor) return;
        factor = f; build();
    }
    int getFactor() const { return factor; }

    // history: last N samples, newest at index N-1. Returns max |interpolated| over the interval
    // between hist[K-1] and hist[K] (phases 1..factor-1). 0 when factor == 1.
    float intervalPeak (const float* hist) const
    {
        float m = 0.f;
        for (int p = 1; p < factor; ++p)
        {
            const float* c = &coef[(size_t) (p - 1) * N];
            float s = 0.f;
            for (int i = 0; i < N; ++i) s += c[i] * hist[i];
            m = std::max (m, std::fabs (s));
        }
        return m;
    }
private:
    static double bessel0 (double x)
    {
        double s = 1.0, t = 1.0;
        for (int k = 1; k < 30; ++k) { t *= (x * 0.5 / k) * (x * 0.5 / k); s += t; }
        return s;
    }
    void build()
    {
        // setFactor() is called from the audio thread when Oversampling changes: keep build() allocation free
        // (the capacity for the largest factor is reserved up front, the scratch lives on the stack)
        if (coef.capacity() < (size_t) 31 * N) coef.reserve ((size_t) 31 * N);
        coef.assign ((size_t) std::max (0, factor - 1) * N, 0.f);
        const double beta = 8.0, i0b = bessel0 (beta), pi = 3.14159265358979323846;
        for (int p = 1; p < factor; ++p)
        {
            const double f = (double) p / factor;
            double sum = 0.0;
            double tmp[N];
            for (int i = 0; i < N; ++i)
            {
                const double d = (K - 1 + f) - i;               // distance from sample i to the interpolated point
                const double sinc = std::fabs (d) < 1e-9 ? 1.0 : std::sin (pi * d) / (pi * d);
                const double r = d / K;                         // window argument in [-1, 1]
                const double w = std::fabs (r) >= 1.0 ? 0.0 : bessel0 (beta * std::sqrt (1.0 - r * r)) / i0b;
                tmp[i] = sinc * w; sum += tmp[i];
            }
            for (int i = 0; i < N; ++i) coef[(size_t) (p - 1) * N + i] = (float) (tmp[i] / sum);   // unity DC gain
        }
    }
    int factor = 1;
    std::vector<float> coef = std::vector<float> ((size_t) 31 * N);
};

// ---------------------------------------------------------------- dither
class Dither
{
public:
    void reset() { std::memset (st, 0, sizeof (st)); }
    // bits 0 = off. shape: 0 none (plain TPDF), 1 basic, 2 optimized, 3 weighted
    float process (float x, int bits, int shape, int ch)
    {
        if (bits <= 0) return x;
        static const float c[4][3] = { { 0, 0, 0 }, { 1.f, 0, 0 }, { 2.f, -1.f, 0 }, { 1.623f, -0.982f, 0.109f } };
        const float q = std::ldexp (1.f, -(bits - 1));
        auto& s = st[ch & 1];
        const auto* k = c[std::max (0, std::min (3, shape))];
        const float v = x - (k[0] * s[0] + k[1] * s[1] + k[2] * s[2]);
        const float d = (rnd() + rnd()) * q * 0.5f;          // TPDF, +-1 LSB
        const float qv = std::round ((v + d) / q) * q;
        s[2] = s[1]; s[1] = s[0]; s[0] = std::max (-4.f * q, std::min (4.f * q, qv - v));
        return qv;
    }
private:
    float rnd() { seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5; return (float) (seed & 0xFFFFFF) / 8388608.f - 1.f; }
    uint32_t seed = 0x1234ABCDu;
    float st[2][3] {};
};

// ---------------------------------------------------------------- parameters
struct LimParams
{
    float gainDb = 0.f;
    float ceilingDb = -1.f;
    float lookaheadMs = 2.f;
    float attack = 1.f;          // 0..1 of the look-ahead window used for the attack ramp
    float releaseMs = 150.f;
    bool  autoRelease = true;
    int   style = 3;
    int   oversample = 4;        // 1,2,4,8,16,32
    bool  truePeak = true;       // forces at least 4x detection
    float linkTransient = 1.f;   // 0..1
    float linkRelease = 1.f;     // 0..1
    bool  midSide = false;
    bool  limiterOn = true;
    bool  unity = false;         // compensate input gain (listen without the loudness boost)
    bool  delta = false;         // output only what the limiter removes
    int   ditherBits = 0;        // 0 off, 16..24
    int   ditherShape = 2;
};

// ---------------------------------------------------------------- one limiter stage (1 or 2 channels)
class LimiterStage
{
public:
    static constexpr int kMaxCh = 2;

    void prepare (double rate, int maxLookaheadSamples)
    {
        sr = rate;
        maxN = std::max (1, maxLookaheadSamples);
        lt = kDetK + maxN;
        for (int c = 0; c < kMaxCh; ++c)
        {
            audio[c].assign ((size_t) pow2 (lt + 8), 0.f);
            gainDelay[c].assign ((size_t) pow2 (lt + 8), 1.f);
            for (auto& b : box[c]) b.assign ((size_t) pow2 (maxN + 8), 1.f);
            dqVal[c].assign ((size_t) pow2 (maxN + 8), 1.f);
            dqIdx[c].assign ((size_t) pow2 (maxN + 8), 0);
        }
        reset();
    }
    int latency() const { return lt; }

    void reset()
    {
        for (int c = 0; c < kMaxCh; ++c)
        {
            std::fill (audio[c].begin(), audio[c].end(), 0.f);
            std::fill (gainDelay[c].begin(), gainDelay[c].end(), 1.f);
            for (auto& b : box[c]) std::fill (b.begin(), b.end(), 1.f);
            std::fill (hist[c], hist[c] + 64, 0.f);
            boxSum[c][0] = boxSum[c][1] = boxSum[c][2] = 0.0;
            boxFill[c][0] = boxFill[c][1] = boxFill[c][2] = 0;   // last window width (0 = not yet built)
            boxPos[c][0] = boxPos[c][1] = boxPos[c][2] = 0;
            dqHead[c] = dqTail[c] = 0; counter[c] = 0;
            envF[c] = envS[c] = 1.f; iPrev[c] = 0.f;
        }
        wPos = 0; curGr = 0.f; blockGr = 0.f;
        gainLin = -1.f; ceilLin = -1.f;
    }

    // In place. r may be null (mono). `gainDb` is applied inside (smoothed).
    void process (float* l, float* r, int n, const LimParams& p)
    {
        const int nCh = r ? 2 : 1;
        float* io[2] = { l, r };
        const auto& sd = styles()[(size_t) std::max (0, std::min (7, p.style))];
        const int N = std::max (1, std::min (maxN, (int) std::lround (p.lookaheadMs * 0.001 * sr)));
        const int os = p.truePeak ? std::max (4, p.oversample) : p.oversample;
        tp.setFactor (os);

        // attack ramp width W (in samples, >=1): total support of the cascaded box-cars is W
        const int W = std::max (1, std::min (N + 1, 1 + (int) std::lround (p.attack * N)));
        const int stages = std::max (1, std::min (3, sd.stages));
        int width[3] = { W, 1, 1 };
        if (stages > 1)
        {
            const int total = W + stages - 1;           // sum of widths
            for (int s = 0; s < stages; ++s) width[s] = std::max (1, total / stages + (s < total % stages ? 1 : 0));
        }
        const float tF = std::max (0.0005f, p.releaseMs * 0.001f * (p.autoRelease ? sd.relFast : 1.f));
        const float tS = std::max (0.0005f, p.releaseMs * 0.001f * sd.relSlow);
        const float cF = 1.f - std::exp (-1.f / (tF * (float) sr));
        const float cS = 1.f - std::exp (-1.f / (tS * (float) sr));
        const float wSlow = p.autoRelease ? sd.slowWeight : 0.f;
        const float clipHead = dbToLin (sd.clipDb);
        const int d = std::max (0, lt - kDetK - N);   // extra delay applied to the gain sequence
        const float tgtGain = dbToLin (p.gainDb), tgtCeil = dbToLin (p.ceilingDb);
        if (gainLin < 0.f) { gainLin = tgtGain; ceilLin = tgtCeil; }
        const float sm = 1.f - std::exp (-1.f / (0.01f * (float) sr));
        const int mask = (int) audio[0].size() - 1;
        const int bm = (int) dqVal[0].size() - 1;
        blockGr = 0.f;

        for (int i = 0; i < n; ++i)
        {
            gainLin += sm * (tgtGain - gainLin);
            ceilLin += sm * (tgtCeil - ceilLin);
            float x[2] = { 0.f, 0.f };
            for (int c = 0; c < nCh; ++c)
            {
                float v = io[c][i] * gainLin;
                if (sd.clipDb > 0.f && p.limiterOn) v = softClip (v, ceilLin * clipHead);
                x[c] = v;
                float* h = hist[c];
                std::memmove (h, h + 1, sizeof (float) * (TruePeak::N - 1));
                h[TruePeak::N - 1] = v;
            }
            // ---- detection (refers to audio sample k = n - K)
            float rq[2] = { 1.f, 1.f };
            for (int c = 0; c < nCh; ++c)
            {
                const float* h = hist[c];
                const float s0 = std::fabs (h[TruePeak::K - 1]);
                const float ic = (os > 1) ? tp.intervalPeak (h) : 0.f;
                const float pk = std::max (s0, std::max (ic, iPrev[c]));
                iPrev[c] = ic;
                rq[c] = (p.limiterOn && pk > ceilLin) ? ceilLin / pk : 1.f;
            }
            if (nCh == 2 && p.linkTransient > 0.f)
            {
                const float mn = std::min (rq[0], rq[1]);
                for (int c = 0; c < 2; ++c) rq[c] += p.linkTransient * (mn - rq[c]);
            }
            float sOut[2] = { 1.f, 1.f };
            for (int c = 0; c < nCh; ++c)
            {
                // sliding minimum over the last N+1 required-gain values
                const long long idx = counter[c]++;
                while (dqTail[c] != dqHead[c] && dqVal[c][(size_t) ((dqTail[c] - 1) & bm)] >= rq[c]) --dqTail[c];
                dqVal[c][(size_t) (dqTail[c] & bm)] = rq[c]; dqIdx[c][(size_t) (dqTail[c] & bm)] = idx; ++dqTail[c];
                while (dqIdx[c][(size_t) (dqHead[c] & bm)] < idx - N) ++dqHead[c];
                const float A = dqVal[c][(size_t) (dqHead[c] & bm)];
                // release smoother (instant down, exponential up, never above A)
                envF[c] = A < envF[c] ? A : envF[c] + cF * (A - envF[c]);
                envS[c] = A < envS[c] ? A : envS[c] + cS * (A - envS[c]);
                sOut[c] = envF[c] + wSlow * (envS[c] - envF[c]);
            }
            if (nCh == 2 && p.linkRelease > 0.f)
            {
                const float mn = std::min (sOut[0], sOut[1]);
                for (int c = 0; c < 2; ++c) sOut[c] += p.linkRelease * (mn - sOut[c]);
            }
            float g[2] = { 1.f, 1.f };
            for (int c = 0; c < nCh; ++c)
            {
                float v = sOut[c];
                for (int s = 0; s < stages; ++s) v = boxcar (c, s, v, width[s]);
                g[c] = std::min (1.f, std::max (0.f, v));
            }
            // ---- apply to delayed audio
            float outv[2] = { 0.f, 0.f };
            float minG = 1.f;
            for (int c = 0; c < nCh; ++c)
            {
                audio[c][(size_t) (wPos & mask)] = x[c];
                gainDelay[c][(size_t) (wPos & mask)] = g[c];
                const float xd = audio[c][(size_t) ((wPos - lt) & mask)];
                const float gd = d > 0 ? gainDelay[c][(size_t) ((wPos - d) & mask)] : g[c];
                minG = std::min (minG, gd);
                outv[c] = p.delta ? xd * (1.f - gd) : xd * gd;
                if (p.unity && gainLin > 1e-6f) outv[c] /= gainLin;
            }
            ++wPos;
            curGr = linToDb (minG);
            blockGr = std::min (blockGr, curGr);
            for (int c = 0; c < nCh; ++c) io[c][i] = outv[c];
        }
    }

    float currentGrDb() const { return curGr; }
    float blockGrDb() const { return blockGr; }

private:
    static int pow2 (int v) { int p = 1; while (p < v) p <<= 1; return p; }
    static float softClip (float x, float T)
    {
        const float a = std::fabs (x) / T;
        if (a <= 0.6f) return x;
        const float y = 0.6f + 0.4f * std::tanh ((a - 0.6f) / 0.4f);
        return std::copysign (y * T, x);
    }
    // running mean over the `w` most recent values (history starts at unity gain)
    float boxcar (int c, int s, float v, int w)
    {
        auto& b = box[c][s];
        const int m = (int) b.size() - 1;
        int& pos = boxPos[c][s];
        double& sum = boxSum[c][s];
        int& lastW = boxFill[c][s];
        if (w != lastW)
        {   // window length changed: rebuild the running sum from history
            double t = 0.0; for (int i = 1; i <= w; ++i) t += b[(size_t) ((pos - i) & m)];
            sum = t; lastW = w;
        }
        sum += (double) v - (double) b[(size_t) ((pos - w) & m)];
        b[(size_t) (pos & m)] = v;
        ++pos;
        if ((pos & 1023) == 0)
        {   // remove accumulated rounding drift now and then
            double t = 0.0; for (int i = 1; i <= w; ++i) t += b[(size_t) ((pos - i) & m)];
            sum = t;
        }
        return (float) (sum / w);
    }

    double sr = 48000.0;
    int maxN = 240, lt = 248;
    TruePeak tp;
    float gainLin = -1.f, ceilLin = -1.f;
    float hist[2][64] {};
    float iPrev[2] {};
    std::vector<float> audio[2], gainDelay[2], box[2][3], dqVal[2];
    std::vector<long long> dqIdx[2];
    double boxSum[2][3] {};
    int boxFill[2][3] {}, boxPos[2][3] {};
    int dqHead[2] {}, dqTail[2] {};
    long long counter[2] {};
    float envF[2] {}, envS[2] {};
    int wPos = 0;
    float curGr = 0.f, blockGr = 0.f;
};

// ---------------------------------------------------------------- full chain
// main limiter (optionally in mid/side) -> guard limiter (L/R safety net) -> dither.
// A dry copy delayed by the total latency is kept for bypass and for metering the input.
class LimiterChain
{
public:
    void prepare (double rate)
    {
        sr = rate;
        const int nMax = (int) std::ceil (kMaxLookaheadMs * 0.001 * rate);
        const int nGuard = std::max (1, (int) std::lround (0.001 * rate));
        main.prepare (rate, nMax);
        guard.prepare (rate, nGuard);
        lat = main.latency() + guard.latency();
        size_t sz = 1; while ((int) sz < lat + kChunk + 8) sz <<= 1;
        for (auto& d : dry) d.assign (sz, 0.f);
        dpos = 0; reset();
    }
    int latency() const { return lat; }
    void reset()
    {
        main.reset(); guard.reset(); dith.reset(); byMix = 0.f; byPrimed = false;
        for (auto& d : dry) std::fill (d.begin(), d.end(), 0.f);
        grBlock = 0.f; grNow = 0.f;
    }

    // l/r processed in place (r may be null). dryOut (optional, 2 buffers) receives the delayed unprocessed input.
    void process (float* l, float* r, int n, const LimParams& p, bool bypass, float* dryL = nullptr, float* dryR = nullptr)
    {
        grBlock = 0.f;
        for (int off = 0; off < n; off += kChunk)
        {
            const int m = std::min (kChunk, n - off);
            processChunk (l + off, r ? r + off : nullptr, m, p, bypass, dryL ? dryL + off : nullptr, dryR ? dryR + off : nullptr);
        }
    }

    float blockGrDb() const { return grBlock; }
    float currentGrDb() const { return grNow; }

private:
    static constexpr int kChunk = 256;
    void processChunk (float* l, float* r, int n, const LimParams& p, bool bypass, float* dryL, float* dryR)
    {
        const int nCh = r ? 2 : 1;
        float* io[2] = { l, r };
        const int mask = (int) dry[0].size() - 1;
        for (int c = 0; c < nCh; ++c)
        {
            auto& d = dry[c];
            for (int i = 0; i < n; ++i) d[(size_t) ((dpos + i) & mask)] = io[c][i];
        }
        std::vector<float>* dd = dry;
        auto readDry = [&] (int c, int i) { return dd[c][(size_t) ((dpos + i - lat) & mask)]; };

        const bool ms = p.midSide && nCh == 2;
        if (ms)
            for (int i = 0; i < n; ++i) { const float a = l[i], b = r[i]; l[i] = 0.5f * (a + b); r[i] = 0.5f * (a - b); }
        main.process (l, r, n, p);
        if (ms)
            for (int i = 0; i < n; ++i) { const float m = l[i], s = r[i]; l[i] = m + s; r[i] = m - s; }

        LimParams g;
        g.gainDb = 0.f; g.ceilingDb = p.ceilingDb; g.lookaheadMs = 1.f; g.attack = 1.f; g.releaseMs = 40.f;
        g.autoRelease = false; g.style = 6; g.oversample = 4; g.truePeak = true;
        g.linkTransient = 1.f; g.linkRelease = 1.f; g.limiterOn = p.limiterOn && ! p.delta && ! p.unity;
        guard.process (l, r, n, g);
        grBlock = std::min (grBlock, main.blockGrDb() + guard.blockGrDb());
        grNow = main.currentGrDb() + guard.currentGrDb();

        if (p.ditherBits > 0 && ! p.delta)
            for (int c = 0; c < nCh; ++c)
                for (int i = 0; i < n; ++i) io[c][i] = dith.process (io[c][i], p.ditherBits, p.ditherShape, c);

        // bypass: short linear crossfade to the latency-aligned dry signal (no click when toggled)
        const float byTarget = bypass ? 1.f : 0.f;
        const float byStep = 1.f / (float) std::max (1, (int) (0.01 * sr));
        float bm = byPrimed ? byMix : byTarget;   // no fade right after prepare / reset
        byPrimed = true;
        for (int i = 0; i < n; ++i)
        {
            bm = byTarget > bm ? std::min (byTarget, bm + byStep) : std::max (byTarget, bm - byStep);
            for (int c = 0; c < nCh; ++c)
            {
                const float v = readDry (c, i);
                float* dst = c == 0 ? dryL : dryR;
                if (dst) dst[i] = v;
                if (bm >= 1.f) io[c][i] = v;
                else if (bm > 0.f) io[c][i] += (v - io[c][i]) * bm;
            }
        }
        byMix = bm;
        dpos = (dpos + n) & mask;
    }

    double sr = 48000.0;
    int lat = 0, dpos = 0;
    LimiterStage main, guard;
    Dither dith;
    std::vector<float> dry[2];
    float grBlock = 0.f, grNow = 0.f, byMix = 0.f;
    bool byPrimed = false;
};
} // namespace lm
