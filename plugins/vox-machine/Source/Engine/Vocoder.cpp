#include "Vocoder.h"

namespace vm::dsp
{
void Vocoder::prepare (double sampleRate)
{
    sr = sampleRate;
    needsDesign = true;
    design();
    reset();
}

void Vocoder::reset()
{
    for (auto& b : band)
    {
        b.mod1.reset(); b.mod2.reset(); b.cl1.reset(); b.cl2.reset(); b.cr1.reset(); b.cr2.reset();
        b.env = 0;
    }
    for (auto& e : envOut) e.store (0.0f);
}

void Vocoder::setSettings (const VocoderSettings& s)
{
    const int nb = std::max (8, std::min (kMaxBands, s.bands));
    if (nb != numBands || s.formantSemis != settings.formantSemis || s.bandWidth != settings.bandWidth
        || s.emphasis != settings.emphasis)
        needsDesign = true;
    if (nb != numBands)
        for (auto& b : band) b.env = 0;
    numBands = nb;
    settings = s;
    atkCoef = onePoleCoef (settings.envAttackMs, sr);
    relCoef = onePoleCoef (settings.envReleaseMs, sr);
    if (needsDesign) design();
}

void Vocoder::design()
{
    needsDesign = false;
    const float lo = 90.0f, hi = std::min (11000.0f, 0.40f * (float) sr);
    const float ratio = std::pow (hi / lo, 1.0f / (float) (numBands - 1));
    const float sq = std::sqrt (ratio);
    const float q0 = 1.0f / (sq - 1.0f / sq);                         // band edges touch
    const float q = q0 * (1.8f - 1.3f * clampf (settings.bandWidth, 0.0f, 1.0f)); // narrow 1.8x .. wide 0.5x
    const float shift = std::exp2 (settings.formantSemis / 12.0f);
    const float nyq = 0.5f * (float) sr;
    const float tilt = clampf (settings.emphasis, 0.0f, 1.0f) * 0.5f;  // up to +3 dB/oct

    for (int i = 0; i < numBands; ++i)
    {
        const float fc = lo * std::pow (ratio, (float) i);
        bandHz[(size_t) i] = fc;
        auto& b = band[(size_t) i];
        b.mod1.bandPass (sr, fc, q);
        b.mod2.bandPass (sr, fc, q);
        const float fcar = fc * shift;
        if (fcar > 0.46f * (float) sr || fcar < 20.0f)
        {
            b.gain = 0.0f;
            continue;
        }
        b.cl1.bandPass (sr, fcar, q); b.cl2.bandPass (sr, fcar, q);
        b.cr1.bandPass (sr, fcar, q); b.cr2.bandPass (sr, fcar, q);
        // White unit-RMS carrier through the band has RMS sqrt(enbw / nyquist): undo that so each
        // output band carries the voice band's RMS level.
        const float enbw = kPi * fcar / (4.0f * q);
        const float frac = clampf (enbw / nyq, 1.0e-5f, 1.0f);
        b.gain = (1.0f / std::sqrt (frac)) * std::pow (fc / 1000.0f, tilt);
    }
    // overlapping bands (wide setting) sum hotter: keep loudness roughly constant
    makeup = std::sqrt (q / q0) * 1.4f;
}

void Vocoder::process (const float* voice, const float* carL, const float* carR, float* outL, float* outR, int numSamples)
{
    const int nb = numBands;
    for (int n = 0; n < numSamples; ++n) { outL[n] = 0; outR[n] = 0; }

    for (int i = 0; i < nb; ++i)
    {
        auto& b = band[(size_t) i];
        float env = b.env;
        const float g = b.gain * makeup;
        for (int n = 0; n < numSamples; ++n)
        {
            const float m = b.mod2.process (b.mod1.process (voice[n]));
            if (! settings.freeze)
            {
                const float p = m * m;
                const float c = p > env ? atkCoef : relCoef;
                env = p + (env - p) * c;
            }
            const float e = std::sqrt (env) * g;
            outL[n] += b.cl2.process (b.cl1.process (carL[n])) * e;
            outR[n] += b.cr2.process (b.cr1.process (carR[n])) * e;
        }
        b.env = flushDenorm (env);
        envOut[(size_t) i].store (std::sqrt (b.env), std::memory_order_relaxed);
    }
}
} // namespace vm::dsp
