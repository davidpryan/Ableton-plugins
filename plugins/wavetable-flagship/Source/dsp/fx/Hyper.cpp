#include "dsp/fx/Hyper.h"

namespace tessera::fx
{

void HyperEffect::prepare (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& l : line) l.prepare ((int) (0.05 * sr));
    for (auto& l : dimLine) l.prepare ((int) (0.03 * sr));
    dimAp[0].prepare ((int) (0.0043 * sr), 0.5f);
    dimAp[1].prepare ((int) (0.0057 * sr), 0.5f);

    // Voices alternate left/right so any voice count stays balanced.
    static constexpr float pans[kMaxVoices] = { -1.0f, 1.0f, -0.5f, 0.5f, -0.25f, 0.25f, -0.75f, 0.75f };
    for (int i = 0; i < kMaxVoices; ++i)
    {
        panL[i] = std::sqrt (1.0f - 0.9f * pans[i]);
        panR[i] = std::sqrt (1.0f + 0.9f * pans[i]);
        rateMul[i] = 0.82f + 0.36f * (float) ((i * 5) % 8) / 7.0f;
        baseMs[i] = 9.0f + 1.7f * (float) i;
        weight[i].setup (sr, 30.0f);
    }
    rate.setup (sr, 40.0f); detune.setup (sr, 30.0f); dim.setup (sr, 30.0f); mix.setup (sr, 20.0f);
    reset();
}

void HyperEffect::reset()
{
    for (auto& l : line) l.clear();
    for (auto& l : dimLine) l.clear();
    for (auto& a : dimAp) a.clear();
    for (int i = 0; i < kMaxVoices; ++i) phase[i] = (float) i / (float) kMaxVoices;
    primed = false;
}

void HyperEffect::process (juce::AudioBuffer<float>& buffer, int start, int n, const float* v, const FxContext&)
{
    auto [L, R] = channels (buffer, start);
    const int nv = std::clamp (pvInt (v, PID::fxHyperVoices), 2, kMaxVoices);
    const float rateHz = 0.1f * std::pow (80.0f, std::clamp (pv (v, PID::fxHyperRate), 0.0f, 1.0f));
    rate.set (rateHz); detune.set (pv (v, PID::fxHyperDetune)); dim.set (pv (v, PID::fxHyperDim));
    mix.set (pv (v, PID::fxHyperMix));
    for (int k = 0; k < kMaxVoices; ++k) weight[k].set (k < nv ? 1.0f : 0.0f);
    if (! primed)
    {
        rate.snap (rateHz); detune.snap (detune.t); dim.snap (dim.t); mix.snap (mix.t);
        for (int k = 0; k < kMaxVoices; ++k) weight[k].snap (weight[k].t);
        primed = true;
    }
    const float msToSamp = 0.001f * (float) sr, invSr = 1.0f / (float) sr;

    for (int i = 0; i < n; ++i)
    {
        const float xl = L[i], xr = R[i];
        line[0].write (xl);
        line[1].write (xr);
        const float rt = rate.next(), det = detune.next(), dm = dim.next(), mx = mix.next();
        // keep pitch deviation under ~4 % however fast the LFO is running
        const float amp = det * std::min (6.0f, 40.0f / (kTwoPi * rt));

        float oL = 0, oR = 0, sumW = 0;
        for (int k = 0; k < kMaxVoices; ++k)
        {
            const float w = weight[k].next();
            phase[k] = wrap01 (phase[k] + rt * rateMul[k] * invSr);
            if (w < 1e-4f) continue;
            const float d = (baseMs[k] + amp * std::sin (kTwoPi * phase[k])) * msToSamp;
            oL += w * panL[k] * line[0].read (d);
            oR += w * panR[k] * line[1].read (d);
            sumW += w;
        }
        const float norm = 1.0f / std::sqrt (std::max (sumW, 1.0f));
        oL *= norm; oR *= norm;

        // Dimension: allpass diffusion plus an opposite-polarity cross-channel feed
        const float aL = dimAp[0].process (oL), aR = dimAp[1].process (oR);
        dimLine[0].write (aL);
        dimLine[1].write (aR);
        const float cx = dm * 0.6f;
        const float wl = (aL + cx * dimLine[1].read (0.0066f * (float) sr)) / std::sqrt (1.0f + cx * cx);
        const float wr = (aR - cx * dimLine[0].read (0.0079f * (float) sr)) / std::sqrt (1.0f + cx * cx);

        L[i] = xl + mx * (wl - xl);
        R[i] = xr + mx * (wr - xr);
    }
}

} // namespace tessera::fx
