#include "dsp/DspUtil.h"
#include "dsp/fx/EqFilterLofi.h"

namespace tessera::fx
{

//==============================================================================
void EqEffect::prepare (double sampleRate, int)
{
    sr = sampleRate;
    for (Smooth* s : { &lf, &mf, &hf }) s->setup (sr / 32.0, 25.0f);
    for (Smooth* s : { &lg, &mg, &mq, &hg }) s->setup (sr / 32.0, 25.0f);
    reset();
}

void EqEffect::reset()
{
    low.reset(); mid.reset(); high.reset();
    primed = false;
}

void EqEffect::process (juce::AudioBuffer<float>& buffer, int start, int n, const float* v, const FxContext&)
{
    auto p = channels (buffer, start);
    float* io[2] = { p.l, p.r };
    lf.set (std::log2 (pv (v, PID::fxEqLowFreq))); lg.set (pv (v, PID::fxEqLowGain));
    mf.set (std::log2 (pv (v, PID::fxEqMidFreq))); mg.set (pv (v, PID::fxEqMidGain)); mq.set (pv (v, PID::fxEqMidQ));
    hf.set (std::log2 (pv (v, PID::fxEqHighFreq))); hg.set (pv (v, PID::fxEqHighGain));
    if (! primed)
    {
        for (Smooth* s : { &lf, &lg, &mf, &mg, &mq, &hf, &hg }) s->snap (s->t);
        primed = true;
    }
    for (int s = 0; s < n; s += 32)
    {
        const int m = std::min (32, n - s);
        low.setLowShelf (sr, std::exp2 (lf.next()), lg.next());
        mid.setPeak (sr, std::exp2 (mf.next()), mg.next(), std::max (0.1f, mq.next()));
        high.setHighShelf (sr, std::exp2 (hf.next()), hg.next());
        for (int i = s; i < s + m; ++i)
            for (int c = 0; c < 2; ++c)
                io[c][i] = high.process (c, mid.process (c, low.process (c, io[c][i])));
    }
}

//==============================================================================
void FilterEffect::prepare (double sampleRate, int)
{
    sr = sampleRate;
    filter.prepare (sr);
    for (Smooth* s : { &cutoff, &res, &drive, &morph }) s->setup (sr / 16.0, 15.0f);
    mix.setup (sr / 16.0, 15.0f);
    reset();
}

void FilterEffect::reset()
{
    filter.reset();
    primed = false;
    lastType = -1;
}

void FilterEffect::process (juce::AudioBuffer<float>& buffer, int start, int n, const float* v, const FxContext&)
{
    auto p = channels (buffer, start);
    float* io[2] = { p.l, p.r };
    const int type = std::clamp (pvInt (v, PID::fxFilterType), 0, 17);
    if (type != lastType) { filter.setType ((FilterType) type); lastType = type; }
    cutoff.set (std::log2 (pv (v, PID::fxFilterCutoff))); res.set (pv (v, PID::fxFilterRes));
    drive.set (pv (v, PID::fxFilterDrive)); morph.set (pv (v, PID::fxFilterVar)); mix.set (pv (v, PID::fxFilterMix));
    if (! primed)
    {
        for (Smooth* s : { &cutoff, &res, &drive, &morph, &mix }) s->snap (s->t);
        primed = true;
    }
    for (int s = 0; s < n; s += 16)
    {
        const int m = std::min (16, n - s);
        filter.setParams (std::exp2 (cutoff.next()), res.next(), drive.next(), morph.next());
        const float mx = mix.next();
        for (int i = s; i < s + m; ++i)
        {
            float l = io[0][i], r = io[1][i];
            filter.process (l, r);
            if (! isFiniteSafe (l) || ! isFiniteSafe (r)) { filter.reset(); l = r = 0.0f; }
            io[0][i] += mx * (l - io[0][i]);
            io[1][i] += mx * (r - io[1][i]);
        }
    }
}

//==============================================================================
void LoFiEffect::prepare (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& l : wowLine) l.prepare ((int) (0.03 * sr));
    bits.setup (sr, 20.0f); rateHz.setup (sr, 20.0f); noiseAmt.setup (sr, 30.0f); wow.setup (sr, 80.0f); mix.setup (sr, 20.0f);
    noise[0].s = 12345u; noise[1].s = 987654321u;
    reset();
}

void LoFiEffect::reset()
{
    for (auto& l : wowLine) l.clear();
    wowPhase[0] = 0.0f; wowPhase[1] = 0.3f; wowPhase[2] = 0.6f;
    hold[0] = hold[1] = hissState[0] = hissState[1] = 0.0f;
    holdPhase = 0.0f;
    primed = false;
}

void LoFiEffect::process (juce::AudioBuffer<float>& buffer, int start, int n, const float* v, const FxContext&)
{
    auto p = channels (buffer, start);
    float* io[2] = { p.l, p.r };
    bits.set (std::clamp (pv (v, PID::fxLofiBits), 1.0f, 16.0f)); rateHz.set (std::log2 (pv (v, PID::fxLofiRate)));
    noiseAmt.set (pv (v, PID::fxLofiNoise)); wow.set (pv (v, PID::fxLofiWow)); mix.set (pv (v, PID::fxLofiMix));
    if (! primed)
    {
        for (Smooth* s : { &bits, &rateHz, &noiseAmt, &wow, &mix }) s->snap (s->t);
        primed = true;
    }
    static constexpr float wowHz[3] = { 0.55f, 0.91f, 6.1f };
    const float invSr = 1.0f / (float) sr;

    for (int i = 0; i < n; ++i)
    {
        const float b = bits.next(), rh = std::exp2 (rateHz.next()), na = noiseAmt.next(), wo = wow.next(), mx = mix.next();
        for (int k = 0; k < 3; ++k) wowPhase[k] = wrap01 (wowPhase[k] + wowHz[k] * invSr);
        // wow (slow) + flutter (fast) as a modulated delay, in samples; zero depth = zero delay
        const float depthMs = wo * 5.0f;
        const float dly = (depthMs * (1.0f + 0.7f * std::sin (kTwoPi * wowPhase[0]) + 0.3f * std::sin (kTwoPi * wowPhase[1]))
                           + wo * 0.07f * std::sin (kTwoPi * wowPhase[2])) * 0.001f * (float) sr + 2.0f;

        holdPhase += rh * invSr;
        const bool tick = holdPhase >= 1.0f;
        if (tick) holdPhase -= std::floor (holdPhase);
        const float levels = std::exp2 (b - 1.0f);

        for (int c = 0; c < 2; ++c)
        {
            const float x = io[c][i];
            wowLine[c].write (x);
            float y = wo > 1e-4f ? wowLine[c].read (dly) : wowLine[c].read (2.0f);
            if (tick || rh >= (float) sr) hold[c] = y;
            y = hold[c];
            if (b < 15.99f) y = std::round (y * levels) / levels;
            // hiss: white noise tilted towards the highs
            const float nz = noise[c].next();
            const float hiss = nz - hissState[c];
            hissState[c] = nz * 0.6f;
            y += na * na * 0.06f * hiss;
            // wet path is delayed by 2 samples (cubic interpolator minimum); delay the dry to match
            io[c][i] = wowLine[c].read (2.0f) + mx * (y - wowLine[c].read (2.0f));
        }
    }
}

} // namespace tessera::fx
