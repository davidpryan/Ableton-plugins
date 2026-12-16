#include "dsp/fx/Delay.h"

namespace tessera::fx
{

void DelayEffect::prepare (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& l : line) l.prepare ((int) (kMaxSeconds * sr) + 16);
    timeL.setup (sr, 90.0f); timeR.setup (sr, 90.0f);       // slew = tape-style pitch glide on time changes
    fb.setup (sr, 30.0f); wobble.setup (sr, 100.0f); mix.setup (sr, 20.0f);
    lowHz.setup (sr / 32.0, 30.0f); highHz.setup (sr / 32.0, 30.0f);
    reset();
}

void DelayEffect::reset()
{
    for (auto& l : line) l.clear();
    hpState[0] = hpState[1] = lpState[0] = lpState[1] = 0.0f;
    wobblePhase[0] = 0.0f; wobblePhase[1] = 0.37f; wobblePhase[2] = 0.71f;
    primed = false;
}

void DelayEffect::process (juce::AudioBuffer<float>& buffer, int start, int n, const float* v, const FxContext& ctx)
{
    auto p = channels (buffer, start);
    float* io[2] = { p.l, p.r };
    const int mode = std::clamp (pvInt (v, PID::fxDelayMode), 0, 2);
    const float maxSamp = kMaxSeconds * (float) sr - 8.0f;

    float tl, tr;
    if (pvBool (v, PID::fxDelaySync))
    {
        const double secPerBeat = 60.0 / std::max (20.0, ctx.bpm);
        tl = (float) (syncDivisionInBeats (pvInt (v, PID::fxDelayDivL)) * secPerBeat * sr);
        tr = (float) (syncDivisionInBeats (pvInt (v, PID::fxDelayDivR)) * secPerBeat * sr);
    }
    else
    {
        tl = pv (v, PID::fxDelayTimeL) * 0.001f * (float) sr;
        tr = pv (v, PID::fxDelayTimeR) * 0.001f * (float) sr;
    }
    tl = std::clamp (tl, 4.0f, maxSamp);
    tr = std::clamp (tr, 4.0f, maxSamp);
    if (mode == 2) tr = tl;

    const float feedback = std::clamp (pv (v, PID::fxDelayFb), 0.0f, 0.97f);
    timeL.set (tl); timeR.set (tr); fb.set (feedback); wobble.set (pv (v, PID::fxDelayMod));
    mix.set (pv (v, PID::fxDelayMix)); lowHz.set (std::log2 (pv (v, PID::fxDelayLow)));
    highHz.set (std::log2 (pv (v, PID::fxDelayHigh)));
    if (! primed)
    {
        timeL.snap (tl); timeR.snap (tr); fb.snap (feedback); wobble.snap (wobble.t); mix.snap (mix.t);
        lowHz.snap (lowHz.t); highHz.snap (highHz.t);
        primed = true;
    }
    {   // tail estimate: time to fall 60 dB through the feedback loop
        const double t = std::max (tl, tr) / sr;
        tail.store (feedback < 0.05f ? t * 1.5 : std::min (30.0, t * (1.0 + 6.9 / -std::log (std::max (0.05, (double) feedback)))));
    }

    const float invSr = 1.0f / (float) sr;
    static constexpr float wobbleHz[3] = { 0.31f, 0.83f, 5.3f };
    float hpC = 0, lpC = 0;

    for (int i = 0; i < n; ++i)
    {
        if ((i & 31) == 0)
        {
            hpC = onePoleCoef (sr, std::exp2 (lowHz.next()));
            lpC = onePoleCoef (sr, std::exp2 (highHz.next()));
        }
        const float dl = timeL.next(), dr = timeR.next(), f = fb.next(), wb = wobble.next(), mx = mix.next();
        for (int k = 0; k < 3; ++k) wobblePhase[k] = wrap01 (wobblePhase[k] + wobbleHz[k] * invSr);
        // slow drift + wow + flutter, in samples
        const float wobSamp = wb * (0.0025f * std::sin (kTwoPi * wobblePhase[0]) + 0.0009f * std::sin (kTwoPi * wobblePhase[1])
                                    + 0.00006f * std::sin (kTwoPi * wobblePhase[2])) * (float) sr;
        const float wobR = wb * (0.0025f * std::sin (kTwoPi * (wobblePhase[0] + 0.25f)) + 0.0009f * std::sin (kTwoPi * (wobblePhase[1] + 0.4f))
                                 + 0.00006f * std::sin (kTwoPi * (wobblePhase[2] + 0.5f))) * (float) sr;

        float y[2] = { line[0].read (dl + wobSamp), line[1].read (dr + (mode == 2 ? wobSamp : wobR)) };
        for (int c = 0; c < 2; ++c)
        {
            // feedback-path filters: highpass (low cut) and lowpass (high cut); also colours the audible echo
            lpState[c] += lpC * (y[c] - lpState[c]);
            hpState[c] += hpC * (lpState[c] - hpState[c]);
            y[c] = lpState[c] - hpState[c];
            if (std::fabs (y[c]) < 1e-20f) y[c] = 0.0f;
        }
        const float sat[2] = { fastTanh (y[0] * 0.8f) * 1.25f * f, fastTanh (y[1] * 0.8f) * 1.25f * f };
        const float xl = io[0][i], xr = io[1][i], m = 0.5f * (xl + xr);
        switch (mode)
        {
            case 0: line[0].write (xl + sat[0]); line[1].write (xr + sat[1]); break;
            case 1: line[0].write (m + sat[1]);  line[1].write (sat[0]);      break;
            default: line[0].write (m + sat[0]); line[1].write (m + sat[1]);  break;
        }
        float dg, wg;
        djMix (mx, dg, wg);
        io[0][i] = xl * dg + y[0] * wg;
        io[1][i] = xr * dg + y[1] * wg;
    }
}

} // namespace tessera::fx
