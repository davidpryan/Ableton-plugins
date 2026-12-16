#include "dsp/fx/Flanger.h"

namespace tessera::fx
{

void FlangerEffect::prepare (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& l : line) l.prepare ((int) (0.012 * sr));
    for (auto& d : dc) d.setup (sr, 20.0f);
    rate.setup (sr, 50.0f); depth.setup (sr, 30.0f); fb.setup (sr, 30.0f); spread.setup (sr, 30.0f); mix.setup (sr, 20.0f);
    reset();
}

void FlangerEffect::reset()
{
    for (auto& l : line) l.clear();
    for (auto& d : dc) d.reset();
    phase = 0.0f;
    primed = false;
}

void FlangerEffect::process (juce::AudioBuffer<float>& buffer, int start, int n, const float* v, const FxContext&)
{
    auto p = channels (buffer, start);
    float* io[2] = { p.l, p.r };
    rate.set (pv (v, PID::fxFlangerRate)); depth.set (pv (v, PID::fxFlangerDepth));
    fb.set (std::clamp (pv (v, PID::fxFlangerFb), -0.95f, 0.95f)); spread.set (pv (v, PID::fxFlangerSpread));
    mix.set (pv (v, PID::fxFlangerMix));
    if (! primed)
    {
        rate.snap (rate.t); depth.snap (depth.t); fb.snap (fb.t); spread.snap (spread.t); mix.snap (mix.t);
        primed = true;
    }
    const float msToSamp = 0.001f * (float) sr, invSr = 1.0f / (float) sr;

    for (int i = 0; i < n; ++i)
    {
        const float r = rate.next(), dp = depth.next(), f = fb.next(), sp = spread.next(), mx = mix.next();
        phase = wrap01 (phase + r * invSr);
        const float wetGain = 1.0f - 0.45f * std::fabs (f);
        for (int c = 0; c < 2; ++c)
        {
            const float lfo = 0.5f + 0.5f * std::sin (kTwoPi * (phase + (c ? 0.5f * sp : 0.0f)));
            const float dMs = 0.3f * std::exp2 (5.0f * dp * lfo);     // 0.3 .. ~9.6 ms, exponential sweep
            const float y = line[c].read (dMs * msToSamp);
            const float x = io[c][i];
            line[c].write (x + fastTanh (dc[c].process (y * f)));
            io[c][i] = x + mx * (y * wetGain - x);
        }
    }
}

//==============================================================================
void PhaserEffect::prepare (double sampleRate, int)
{
    sr = sampleRate;
    rate.setup (sr, 50.0f); depth.setup (sr, 30.0f); freq.setup (sr, 30.0f); fb.setup (sr, 30.0f);
    spread.setup (sr, 30.0f); mix.setup (sr, 20.0f); stages.setup (sr, 60.0f);
    reset();
}

void PhaserEffect::reset()
{
    std::fill (&state[0][0], &state[0][0] + 2 * kMaxStages, 0.0f);
    fbState[0] = fbState[1] = 0.0f;
    phase = 0.0f;
    primed = false;
}

void PhaserEffect::process (juce::AudioBuffer<float>& buffer, int start, int n, const float* v, const FxContext&)
{
    auto p = channels (buffer, start);
    float* io[2] = { p.l, p.r };
    rate.set (pv (v, PID::fxPhaserRate)); depth.set (pv (v, PID::fxPhaserDepth)); freq.set (std::log2 (pv (v, PID::fxPhaserFreq)));
    fb.set (std::clamp (pv (v, PID::fxPhaserFb), -0.95f, 0.95f)); spread.set (pv (v, PID::fxPhaserSpread));
    mix.set (pv (v, PID::fxPhaserMix)); stages.set ((float) std::clamp (pvInt (v, PID::fxPhaserStages), 2, kMaxStages));
    if (! primed)
    {
        rate.snap (rate.t); depth.snap (depth.t); freq.snap (freq.t); fb.snap (fb.t); spread.snap (spread.t);
        mix.snap (mix.t); stages.snap (stages.t);
        primed = true;
    }
    const float invSr = 1.0f / (float) sr;
    const float maxHz = std::min (18000.0f, 0.45f * (float) sr);

    for (int i = 0; i < n; ++i)
    {
        const float r = rate.next(), dp = depth.next(), lf = freq.next(), f = fb.next(), sp = spread.next(), mx = mix.next();
        const float st = std::clamp (stages.next(), 2.0f, (float) kMaxStages);
        phase = wrap01 (phase + r * invSr);
        const int s0 = (int) st;
        const float frac = st - (float) s0;
        for (int c = 0; c < 2; ++c)
        {
            const float lfo = std::sin (kTwoPi * (phase + (c ? 0.5f * sp : 0.0f)));
            const float fc = std::clamp (std::exp2 (lf + 2.0f * dp * lfo), 20.0f, maxHz);
            const float t = std::tan (kPi * fc * invSr);
            const float a = (t - 1.0f) / (t + 1.0f);
            const float x = io[c][i];
            float s = x + f * fbState[c];
            float tapLo = s, tapHi = s;
            for (int k = 0; k < kMaxStages; ++k)
            {
                const float y = a * s + state[c][k];
                state[c][k] = s - a * y;
                s = y;
                if (k + 1 == s0) tapLo = s;
                if (k + 1 == s0 + 1) tapHi = s;
            }
            const float wet = tapLo + frac * (tapHi - tapLo);
            fbState[c] = fastTanh (wet);
            io[c][i] = x + mx * (wet - x);
        }
    }
}

//==============================================================================
void ChorusEffect::prepare (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& l : line) l.prepare ((int) (0.09 * sr));
    rate.setup (sr, 50.0f); depth.setup (sr, 30.0f); delay.setup (sr, 40.0f); fb.setup (sr, 30.0f);
    lpfHz.setup (sr / 32.0, 30.0f); mix.setup (sr, 20.0f);
    for (auto& w : weight) w.setup (sr, 40.0f);
    reset();
}

void ChorusEffect::reset()
{
    for (auto& l : line) l.clear();
    lpf.reset();
    fbState[0] = fbState[1] = 0.0f;
    for (int k = 0; k < kMaxVoices; ++k) phase[k] = (float) k / (float) kMaxVoices;
    primed = false;
}

void ChorusEffect::process (juce::AudioBuffer<float>& buffer, int start, int n, const float* v, const FxContext&)
{
    auto p = channels (buffer, start);
    float* io[2] = { p.l, p.r };
    const int nv = std::clamp (pvInt (v, PID::fxChorusVoices), 1, kMaxVoices);
    rate.set (pv (v, PID::fxChorusRate)); depth.set (pv (v, PID::fxChorusDepth)); delay.set (pv (v, PID::fxChorusDelay));
    fb.set (std::clamp (pv (v, PID::fxChorusFb), 0.0f, 0.95f)); mix.set (pv (v, PID::fxChorusMix));
    lpfHz.set (std::log2 (pv (v, PID::fxChorusLpf)));
    for (int k = 0; k < kMaxVoices; ++k) weight[k].set (k < nv ? 1.0f : 0.0f);
    if (! primed)
    {
        rate.snap (rate.t); depth.snap (depth.t); delay.snap (delay.t); fb.snap (fb.t); mix.snap (mix.t); lpfHz.snap (lpfHz.t);
        for (auto& w : weight) w.snap (w.t);
        primed = true;
    }
    const float msToSamp = 0.001f * (float) sr, invSr = 1.0f / (float) sr;

    for (int s = 0; s < n; s += 32)
    {
        const int m = std::min (32, n - s);
        lpf.setLowpass (sr, std::exp2 (lpfHz.next()), 0.6);
        for (int i = s; i < s + m; ++i)
        {
            const float r = rate.next(), dp = depth.next(), base = delay.next(), f = fb.next(), mx = mix.next();
            float sumW = 0, wv[kMaxVoices];
            for (int k = 0; k < kMaxVoices; ++k) { wv[k] = weight[k].next(); sumW += wv[k]; }
            const float norm = 1.0f / std::max (sumW, 1.0f);
            const float amp = dp * 0.5f * base;
            float lfoSin[kMaxVoices], lfoCos[kMaxVoices];
            for (int k = 0; k < kMaxVoices; ++k)
            {
                phase[k] = wrap01 (phase[k] + r * (1.0f + 0.06f * (float) k) * invSr);
                lfoSin[k] = std::sin (kTwoPi * phase[k]);
                lfoCos[k] = std::cos (kTwoPi * phase[k]);   // right channel runs a quarter cycle ahead
            }
            for (int c = 0; c < 2; ++c)
            {
                float acc = 0;
                for (int k = 0; k < kMaxVoices; ++k)
                {
                    if (wv[k] < 1e-4f) continue;
                    const float lfo = c ? lfoCos[k] : lfoSin[k];
                    acc += wv[k] * line[c].read ((base + amp * lfo) * msToSamp);
                }
                const float wet = lpf.process (c, acc * norm);
                const float x = io[c][i];
                line[c].write (x + f * fbState[c]);
                fbState[c] = fastTanh (wet);
                io[c][i] = x + mx * (wet - x);
            }
        }
    }
}

} // namespace tessera::fx
