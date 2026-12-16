#include "dsp/DspUtil.h"
#include "dsp/fx/Distortion.h"

namespace tessera::fx
{

DistortionEffect::DistortionEffect()
    : os (2, 2, juce::dsp::Oversampling<float>::filterHalfBandPolyphaseIIR, true, true)
{
}

void DistortionEffect::prepare (double sampleRate, int)
{
    sr = sampleRate;
    os.initProcessing ((size_t) kChunk);
    latency = (int) std::lround (os.getLatencyInSamples());
    for (auto& d : dryDelay) d.prepare (latency + 8);
    for (auto& d : wetDelay) d.prepare (latency + 8);
    drive.setup (sr, 15.0f); toneSm.setup (sr / 32.0, 20.0f); bias.setup (sr, 15.0f);
    outGain.setup (sr, 15.0f); mix.setup (sr, 15.0f);
    for (auto& d : dc) d.setup (sr, 10.0f);
    reset();
}

void DistortionEffect::resetKeepDelay()
{
    os.reset();
    tone.reset();
    for (auto& d : dc) d.reset();
    for (auto& d : wetDelay) d.clear();
    hold[0] = hold[1] = 0; holdPhase = 0;
    lastMode = -1;
    primed = false;
}

void DistortionEffect::reset()
{
    resetKeepDelay();
    for (auto& d : dryDelay) d.clear();
}

void DistortionEffect::processBypassed (juce::AudioBuffer<float>& buffer, int start, int n)
{
    auto [L, R] = channels (buffer, start);
    if (latency <= 0) return;
    for (int i = 0; i < n; ++i)
    {
        const float a = dryDelay[0].readInt (latency), b = dryDelay[1].readInt (latency);
        dryDelay[0].write (L[i]); dryDelay[1].write (R[i]);
        L[i] = a; R[i] = b;
    }
}

float DistortionEffect::shape (int mode, float x) noexcept
{
    switch (mode)
    {
        case 0: return x >= 0.0f ? fastTanh (x) : -(1.0f - std::exp (0.7f * std::max (x, -20.0f))) * 0.95f;  // tube
        case 1: return std::tanh (x);                                                                       // soft clip
        case 2: return std::clamp (x, -1.0f, 1.0f);                                                          // hard clip
        case 3: return x >= 0.0f ? 1.0f - std::exp (-x) : -0.6f * (1.0f - std::exp (std::max (1.6f * x, -30.0f))); // diode
        case 4: { const float t = 0.25f * x + 0.25f; return 4.0f * std::fabs (t - std::floor (t + 0.5f)) - 1.0f; } // linear fold
        case 5: return std::sin (1.5707963f * std::clamp (x, -64.0f, 64.0f));                               // sine fold
        case 6: return x >= 0.0f ? fastTanh (x) : 0.5f * fastTanh (2.0f * x);                                // asymmetric
        case 7: return std::fabs (fastTanh (x));                                                              // rectify
        default: return x;
    }
}

void DistortionEffect::processChunk (float* L, float* R, int n, int mode, const float* v)
{
    float* ch[2] = { L, R };
    const bool oversampled = mode <= 7;

    // per-sample control signals at the base rate
    for (int i = 0; i < n; ++i)
    {
        const float d = drive.next();
        driveArr[i] = d;
        const float g = oversampled ? dbToGain (d * 36.0f) : 1.0f;
        gainArr[i] = g;
        compArr[i] = oversampled ? std::pow (g, -0.35f) : 1.0f;
        biasArr[i] = bias.next() * (oversampled ? 0.5f : 0.1f);
    }

    // keep the dry path aligned with the wet path
    for (int c = 0; c < 2; ++c)
        for (int i = 0; i < n; ++i)
        {
            dryBuf[c][i] = latency > 0 ? dryDelay[c].readInt (latency) : ch[c][i];
            dryDelay[c].write (ch[c][i]);
        }

    if (oversampled)
    {
        juce::dsp::AudioBlock<float> blk (ch, 2, (size_t) n);
        auto up = os.processSamplesUp (blk);
        const int nUp = n * 4;
        for (int c = 0; c < 2; ++c)
        {
            float* p = up.getChannelPointer ((size_t) c);
            for (int k = 0; k < nUp; ++k)
            {
                const int i = k >> 2;
                p[k] = shape (mode, p[k] * gainArr[i] + biasArr[i]);
            }
        }
        os.processSamplesDown (blk);
    }
    else
    {
        const bool crush = mode == 9;
        for (int i = 0; i < n; ++i)
        {
            const float d = driveArr[i];
            bool tick = false;
            if (! crush)
            {
                holdPhase += 1.0f;
                const float period = std::exp2 (6.0f * d);
                if (holdPhase >= period) { holdPhase -= period; tick = true; }
            }
            for (int c = 0; c < 2; ++c)
            {
                float x = ch[c][i] + biasArr[i];
                if (crush)
                {
                    const float levels = std::exp2 (15.0f - 14.0f * d);
                    x = std::round (x * levels) / levels;
                }
                else
                {
                    if (tick) hold[c] = x;
                    x = hold[c];
                }
                ch[c][i] = x;
            }
        }
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < n; ++i)
            {
                const float y = latency > 0 ? wetDelay[c].readInt (latency) : ch[c][i];
                wetDelay[c].write (ch[c][i]);
                ch[c][i] = y;
            }
    }

    // post: auto-gain, tone tilt, DC removal, output gain, mix (in 32-sample sub-blocks for the tone filter)
    const float toneTarget = pv (v, PID::fxDistTone);
    for (int s = 0; s < n; s += 32)
    {
        const int m = std::min (32, n - s);
        toneSm.set (toneTarget);
        const float t = toneSm.next();
        const float tilt = t < 0.5f ? (t - 0.5f) * 36.0f : (t - 0.5f) * 18.0f;
        tone.setHighShelf (sr, 1500.0, tilt, 0.6);
        for (int i = s; i < s + m; ++i)
        {
            const float og = outGain.next(), mx = mix.next();
            for (int c = 0; c < 2; ++c)
            {
                float y = ch[c][i] * compArr[i];
                y = tone.process (c, y);
                y = dc[c].process (y);
                if (! isFiniteSafe (y)) { y = 0.0f; tone.reset(); dc[c].reset(); }
                ch[c][i] = dryBuf[c][i] + mx * (y * og - dryBuf[c][i]);
            }
        }
    }
}

void DistortionEffect::process (juce::AudioBuffer<float>& buffer, int start, int n, const float* v, const FxContext&)
{
    const int mode = std::clamp (pvInt (v, PID::fxDistMode), 0, 9);
    drive.set (pv (v, PID::fxDistDrive)); bias.set (pv (v, PID::fxDistBias));
    outGain.set (dbToGain (pv (v, PID::fxDistOut))); mix.set (pv (v, PID::fxDistMix));
    if (! primed)
    {
        drive.snap (drive.t); bias.snap (bias.t); outGain.snap (outGain.t); mix.snap (mix.t);
        toneSm.snap (pv (v, PID::fxDistTone));
        primed = true;
    }
    if (mode != lastMode)
    {
        if (mode <= 7 && lastMode > 7) os.reset();
        if (mode > 7) { hold[0] = hold[1] = 0; holdPhase = 0; }
        lastMode = mode;
    }
    auto [L, R] = channels (buffer, start);
    for (int s = 0; s < n; s += kChunk)
        processChunk (L + s, R + s, std::min (kChunk, n - s), mode, v);
}

} // namespace tessera::fx
