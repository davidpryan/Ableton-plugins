#include "dsp/fx/Compressor.h"

namespace tessera::fx
{

namespace
{
    constexpr float kKnee = 6.0f;

    /** Smoothstep-like helper. */
    inline float fade (float x, float lo, float hi) noexcept
    {
        const float t = std::clamp ((x - lo) / (hi - lo), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }

    /** Downward gain computer: reduction in dB (>= 0) for a level `x` dB relative to the threshold. */
    inline float downward (float x, float slope) noexcept
    {
        if (2.0f * x < -kKnee) return 0.0f;
        if (2.0f * std::fabs (x) <= kKnee) { const float t = x + 0.5f * kKnee; return slope * t * t / (2.0f * kKnee); }
        return slope * x;
    }

    /** Upward gain computer: boost in dB (>= 0) below the threshold (mirror of downward). */
    inline float upward (float x, float slope) noexcept { return downward (-x, slope); }
}

void CompressorEffect::prepare (double sampleRate, int)
{
    sr = sampleRate;
    juce::dsp::ProcessSpec spec { sr, 512u, 2u };
    xover1.prepare (spec); xover2.prepare (spec); xover2b.prepare (spec);
    xover1.setCutoffFrequency (120.0f); xover2.setCutoffFrequency (2500.0f); xover2b.setCutoffFrequency (2500.0f);
    makeup.setup (sr, 20.0f); mix.setup (sr, 20.0f); depth.setup (sr, 30.0f);
    reset();
}

void CompressorEffect::reset()
{
    xover1.reset(); xover2.reset(); xover2b.reset();
    rmsSq = grState = 0.0f;
    for (int b = 0; b < kBands; ++b) { bandMs[b] = 0.0f; bandGain[b] = 0.0f; }
    grDb.store (0.0f);
    primed = false;
}

void CompressorEffect::process (juce::AudioBuffer<float>& buffer, int start, int n, const float* v, const FxContext&)
{
    auto [L, R] = channels (buffer, start);
    makeup.set (dbToGain (pv (v, PID::fxCompGain))); mix.set (pv (v, PID::fxCompMix)); depth.set (pv (v, PID::fxCompDepth));
    if (! primed) { makeup.snap (makeup.t); mix.snap (mix.t); depth.snap (depth.t); primed = true; }
    const int mode = pvInt (v, PID::fxCompMode);
    if (mode != lastMode) { rmsSq = grState = 0.0f; for (int b = 0; b < kBands; ++b) bandGain[b] = 0.0f; lastMode = mode; }
    if (mode == 1) processMulti (L, R, n, v); else processSingle (L, R, n, v);
}

void CompressorEffect::processSingle (float* L, float* R, int n, const float* v)
{
    const float thr = pv (v, PID::fxCompThresh);
    const float slope = 1.0f - 1.0f / std::max (1.0f, pv (v, PID::fxCompRatio));
    const float aAtt = 1.0f - std::exp (-1.0f / (0.001f * std::max (0.05f, pv (v, PID::fxCompAttack)) * (float) sr));
    const float aRel = 1.0f - std::exp (-1.0f / (0.001f * std::max (1.0f, pv (v, PID::fxCompRelease)) * (float) sr));
    const float aRms = 1.0f - std::exp (-1.0f / (0.008f * (float) sr));
    // depth scales how much of the computed reduction is applied
    float maxGr = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float xl = L[i], xr = R[i];
        const float pk = std::max (std::fabs (xl), std::fabs (xr));
        rmsSq += aRms * (0.5f * (xl * xl + xr * xr) - rmsSq);
        const float lvl = 0.5f * (pk + std::sqrt (rmsSq));         // peak/RMS blend, stereo linked
        const float lvlDb = gainToDb (lvl + 1e-9f);
        const float target = downward (lvlDb - thr, slope);
        grState += (target > grState ? aAtt : aRel) * (target - grState);
        if (grState < 1e-6f) grState = 0.0f;
        maxGr = std::max (maxGr, grState);

        const float g = dbToGain (-grState * depth.next()) * makeup.next();
        const float mx = mix.next();
        L[i] = xl + mx * (xl * g - xl);
        R[i] = xr + mx * (xr * g - xr);
    }
    grDb.store (maxGr);
}

void CompressorEffect::processMulti (float* L, float* R, int n, const float* v)
{
    const float thr = pv (v, PID::fxCompThresh);
    const float slope = 1.0f - 1.0f / std::max (1.0f, pv (v, PID::fxCompRatio));
    const float att = std::max (0.05f, pv (v, PID::fxCompAttack)), rel = std::max (1.0f, pv (v, PID::fxCompRelease));
    static constexpr float scale[kBands] = { 1.6f, 1.0f, 0.55f };   // low bands move slower, highs faster
    float aAtt[kBands], aRel[kBands];
    for (int b = 0; b < kBands; ++b)
    {
        aAtt[b] = 1.0f - std::exp (-1.0f / (0.001f * att * scale[b] * (float) sr));
        aRel[b] = 1.0f - std::exp (-1.0f / (0.001f * rel * scale[b] * (float) sr));
    }
    const float aMs = 1.0f - std::exp (-1.0f / (0.004f * (float) sr));
    float maxGr = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float dp = depth.next(), mk = makeup.next(), mx = mix.next();
        const float in[2] = { L[i], R[i] };
        float band[kBands][2];
        for (int c = 0; c < 2; ++c)
        {
            float lo, hi, mid, top, lo2, lo2h;
            xover1.processSample (c, in[c], lo, hi);
            xover2.processSample (c, hi, mid, top);
            xover2b.processSample (c, lo, lo2, lo2h);   // allpass-match the low band to the second crossover
            band[0][c] = lo2 + lo2h; band[1][c] = mid; band[2][c] = top;
        }
        float out[2] = { 0, 0 };
        for (int b = 0; b < kBands; ++b)
        {
            bandMs[b] += aMs * (0.5f * (band[b][0] * band[b][0] + band[b][1] * band[b][1]) - bandMs[b]);
            const float lvlDb = 10.0f * std::log10 (bandMs[b] + 1e-12f);
            const float x = lvlDb - thr;
            // upward boost fades out near silence so the noise floor isn't hauled up
            const float up = std::min (30.0f, upward (x, slope)) * fade (lvlDb, -85.0f, -60.0f);
            const float target = (up - downward (x, slope)) * dp;
            float& g = bandGain[b];
            g += (target < g ? aAtt[b] : aRel[b]) * (target - g);
            if (std::fabs (g) < 1e-6f) g = 0.0f;
            maxGr = std::max (maxGr, -g);
            const float lin = dbToGain (g);
            out[0] += band[b][0] * lin; out[1] += band[b][1] * lin;
        }
        L[i] = in[0] + mx * (out[0] * mk - in[0]);
        R[i] = in[1] + mx * (out[1] * mk - in[1]);
    }
    grDb.store (maxGr);
}

} // namespace tessera::fx
