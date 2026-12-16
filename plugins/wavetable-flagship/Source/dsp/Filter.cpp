#include "Filter.h"
#include <juce_dsp/juce_dsp.h>
#include <cmath>

namespace tessera
{

namespace
{
    constexpr float kPi = juce::MathConstants<float>::pi;

    inline float tanApprox (float x) noexcept
    {
        // x in [0, ~1.5]; Pade-style approximation, accurate to <0.1% below 1.3
        const float x2 = x * x;
        return x * (0.999999492f + x2 * (-0.0958017f + x2 * 0.00115812f))
                 / (1.0f + x2 * (-0.429135f + x2 * (0.00971659f + x2 * -0.0000841215f)));
    }

    inline float gFor (float cutoff, float invSr) noexcept
    {
        const float w = kPi * juce::jlimit (8.0f, 0.49f / invSr, cutoff) * invSr;
        return w < 1.3f ? tanApprox (w) : std::tan (w);
    }

    const float kVowels[5][3] = { { 800, 1150, 2900 }, { 400, 1600, 2700 }, { 300, 2300, 3000 }, { 450, 800, 2830 }, { 325, 700, 2530 } };
}

void MultiFilter::prepare (double sampleRate)
{
    sr = sampleRate;
    invSr = (float) (1.0 / sampleRate);
    const int combSize = (int) (sampleRate / 12.0) + 8;
    for (auto& c : comb) c.assign ((size_t) combSize, 0.0f);
    reset();
    setParams (cutoff, res, drive, morph);
}

void MultiFilter::reset() noexcept
{
    for (auto& ch : svf) for (auto& s : ch) s.reset();
    for (auto& ch : formant) for (auto& s : ch) s.reset();
    for (auto& ch : ladder) for (auto& s : ch) s = 0.0f;
    for (auto& ch : allpass) for (auto& s : ch) s = 0.0f;
    phaserFb[0] = phaserFb[1] = 0.0f;
    for (auto& c : comb) std::fill (c.begin(), c.end(), 0.0f);
    combLp[0] = combLp[1] = 0.0f;
    combWrite = 0;
}

void MultiFilter::setType (FilterType t) noexcept
{
    if (t != type)
    {
        type = t;
        reset();
        setParams (cutoff, res, drive, morph);
    }
}

void MultiFilter::setParams (float cutoffHz, float resonance, float drv, float mph) noexcept
{
    cutoff = cutoffHz; res = juce::jlimit (0.0f, 1.0f, resonance); drive = juce::jlimit (0.0f, 1.0f, drv); morph = juce::jlimit (0.0f, 1.0f, mph);

    driveGain = 1.0f + drive * drive * 24.0f;
    driveComp = 1.0f / std::sqrt (driveGain);

    switch (type)
    {
        case FilterType::LP12: case FilterType::HP12: case FilterType::BP12: case FilterType::Notch:
        case FilterType::Peak: case FilterType::Morph: case FilterType::DirtyLP: case FilterType::DirtyHP:
        {
            g = gFor (cutoff, invSr);
            k = 2.0f - 1.98f * std::pow (res, 0.7f);
            a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
            break;
        }
        case FilterType::LP24: case FilterType::HP24: case FilterType::BP24:
        {
            g = gFor (cutoff, invSr);
            k2 = 1.8478f;                                      // first stage: Butterworth section
            k = 0.7654f * (1.0f - std::pow (res, 0.6f)) + 0.012f; // second stage carries the resonance
            b1 = 1.0f / (1.0f + g * (g + k2)); b2 = g * b1; b3 = g * b2;
            a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
            break;
        }
        case FilterType::LadderLP: case FilterType::LadderHP: case FilterType::DiodeLP:
        {
            const float gg = gFor (cutoff, invSr);
            ladderG = gg / (1.0f + gg);
            ladderK = res * (type == FilterType::DiodeLP ? 4.6f : 4.1f);
            break;
        }
        case FilterType::Formant:
        {
            const float pos = morph * 4.0f;
            const int v = juce::jmin (3, (int) pos);
            const float fr = pos - (float) v;
            const float shift = cutoff / 800.0f;
            const float q = 4.0f + res * 18.0f;
            static const float gains[3] = { 1.0f, 0.7f, 0.4f };
            for (int i = 0; i < 3; ++i)
            {
                const float f = (kVowels[v][i] + (kVowels[v + 1][i] - kVowels[v][i]) * fr) * shift;
                const float gf = gFor (f, invSr);
                formantK[i] = 1.0f / q;
                formantA1[i] = 1.0f / (1.0f + gf * (gf + formantK[i]));
                formantA2[i] = gf * formantA1[i];
                formantA3[i] = gf * formantA2[i];
                formantGain[i] = gains[i];
            }
            break;
        }
        case FilterType::CombPlus: case FilterType::CombMinus:
        {
            const float maxDelay = (float) comb[0].size() - 4.0f;
            combDelay = juce::jlimit (2.0f, juce::jmax (2.0f, maxDelay), (float) sr / juce::jmax (12.0f, cutoff));
            combFeedback = (type == FilterType::CombPlus ? 1.0f : -1.0f) * std::pow (res, 0.5f) * 0.985f;
            combDamp = morph * 0.92f;
            break;
        }
        case FilterType::Phaser:
        {
            const float spread = 1.0f + morph * 2.0f;
            for (int i = 0; i < 8; ++i)
            {
                const float f = juce::jlimit (20.0f, 0.45f * (float) sr, cutoff * std::pow (spread, ((float) i - 3.5f) * 0.25f));
                const float t = gFor (f, invSr);
                apCoef[i] = (t - 1.0f) / (t + 1.0f);
            }
            phaserFeedback = res * 0.92f;
            break;
        }
    }
}

float MultiFilter::processChannel (int ch, float x) noexcept
{
    float lp, bp, hp;
    switch (type)
    {
        case FilterType::LP12: svf[ch][0].tick (x, a1, a2, a3, k, lp, bp, hp); return lp;
        case FilterType::HP12: svf[ch][0].tick (x, a1, a2, a3, k, lp, bp, hp); return hp;
        case FilterType::BP12: svf[ch][0].tick (x, a1, a2, a3, k, lp, bp, hp); return bp * k;
        case FilterType::Notch: svf[ch][0].tick (x, a1, a2, a3, k, lp, bp, hp); return lp + hp;
        case FilterType::Peak: svf[ch][0].tick (x, a1, a2, a3, k, lp, bp, hp); return lp - hp;
        case FilterType::Morph:
        {
            svf[ch][0].tick (x, a1, a2, a3, k, lp, bp, hp);
            const float b = bp * k;
            if (morph < 0.5f) { const float t = morph * 2.0f; return lp * (1.0f - t) + b * t; }
            const float t = (morph - 0.5f) * 2.0f;
            return b * (1.0f - t) + hp * t;
        }
        case FilterType::DirtyLP: svf[ch][0].tickDirty (SvfCore::fastTanh (x), a1, a2, a3, k, lp, bp, hp); return lp;
        case FilterType::DirtyHP: svf[ch][0].tickDirty (SvfCore::fastTanh (x), a1, a2, a3, k, lp, bp, hp); return hp;

        case FilterType::LP24: case FilterType::HP24: case FilterType::BP24:
        {
            float l1, b1o, h1;
            svf[ch][0].tick (x, b1, b2, b3, k2, l1, b1o, h1);
            const float in2 = type == FilterType::LP24 ? l1 : (type == FilterType::HP24 ? h1 : b1o * k2);
            svf[ch][1].tick (in2, a1, a2, a3, k, lp, bp, hp);
            if (type == FilterType::LP24) return lp;
            if (type == FilterType::HP24) return hp;
            return bp * k;
        }

        case FilterType::LadderLP: case FilterType::LadderHP: case FilterType::DiodeLP:
        {
            float* s = ladder[ch];
            const float G = ladderG;
            const float G2 = G * G, G3 = G2 * G, G4 = G3 * G;
            const float inv1g = 1.0f - G; // = 1/(1+g)
            const float S = G3 * s[0] * inv1g + G2 * s[1] * inv1g + G * s[2] * inv1g + s[3] * inv1g;
            const float comp = 1.0f + ladderK * 0.35f; // keep the low end when resonance is up
            float u = (x * comp - ladderK * S) / (1.0f + ladderK * G4);
            u = SvfCore::fastTanh (u);
            float y[4];
            float in = u;
            for (int i = 0; i < 4; ++i)
            {
                if (type == FilterType::DiodeLP) in = SvfCore::fastTanh (in * 1.15f);
                const float v = (in - s[i]) * G;
                y[i] = v + s[i];
                s[i] = y[i] + v;
                in = y[i];
            }
            if (type == FilterType::LadderLP) return y[3];
            if (type == FilterType::DiodeLP) return 0.4f * y[2] + 0.6f * y[3];
            return u - 4.0f * y[0] + 6.0f * y[1] - 4.0f * y[2] + y[3];
        }

        case FilterType::Formant:
        {
            float out = 0.0f;
            for (int i = 0; i < 3; ++i)
            {
                formant[ch][i].tick (x, formantA1[i], formantA2[i], formantA3[i], formantK[i], lp, bp, hp);
                out += bp * formantK[i] * formantGain[i];
            }
            return out * 2.0f;
        }

        case FilterType::CombPlus: case FilterType::CombMinus:
        {
            auto& buf = comb[ch];
            const int size = (int) buf.size();
            float readPos = (float) combWrite - combDelay;
            if (readPos < 0.0f) readPos += (float) size;
            const int i0 = (int) readPos;
            const float fr = readPos - (float) i0;
            const float d = buf[(size_t) i0] + fr * (buf[(size_t) ((i0 + 1) % size)] - buf[(size_t) i0]);
            combLp[ch] += (1.0f - combDamp) * (d - combLp[ch]);
            const float y = x + combFeedback * combLp[ch];
            buf[(size_t) combWrite] = SvfCore::fastTanh (y * 0.5f) * 2.0f;
            if (ch == 1) combWrite = (combWrite + 1) % size;
            return y * (1.0f - 0.45f * std::abs (combFeedback));
        }

        case FilterType::Phaser:
        {
            float in = x + phaserFb[ch] * phaserFeedback;
            for (int i = 0; i < 8; ++i)
            {
                const float y = apCoef[i] * in + allpass[ch][i];
                allpass[ch][i] = in - apCoef[i] * y;
                in = y;
            }
            phaserFb[ch] = SvfCore::fastTanh (in);
            return 0.5f * (x + in);
        }
    }
    return x;
}

void MultiFilter::process (float& left, float& right) noexcept
{
    const bool driven = drive > 0.001f;
    float l = left, r = right;
    if (driven)
    {
        l = SvfCore::fastTanh (l * driveGain) * (1.0f + driveComp) * 0.5f;
        r = SvfCore::fastTanh (r * driveGain) * (1.0f + driveComp) * 0.5f;
    }
    left = processChannel (0, l);
    right = processChannel (1, r);
}

void MultiFilter::computeResponse (FilterType type, float cutoff, float res, float drive, float morph, double sampleRate,
                                   float* magnitudesDb, int numPoints, float minHz, float maxHz)
{
    constexpr int order = 13, n = 1 << order;
    MultiFilter f;
    f.prepare (sampleRate);
    f.setType (type);
    f.setParams (cutoff, res, 0.0f, morph);
    juce::ignoreUnused (drive);

    std::vector<float> buf ((size_t) n * 2, 0.0f);
    constexpr float amp = 0.05f;
    for (int i = 0; i < n; ++i)
    {
        float l = (i == 0 ? amp : 0.0f), r = l;
        f.process (l, r);
        buf[(size_t) i] = l / amp;
    }
    juce::dsp::FFT fft (order);
    fft.performFrequencyOnlyForwardTransform (buf.data(), true);

    for (int p = 0; p < numPoints; ++p)
    {
        const float hz = minHz * std::pow (maxHz / minHz, (float) p / (float) juce::jmax (1, numPoints - 1));
        const float bin = hz * (float) n / (float) sampleRate;
        const int b0 = juce::jlimit (0, n / 2 - 1, (int) bin);
        const float fr = bin - (float) b0;
        const float mag = buf[(size_t) b0] * (1.0f - fr) + buf[(size_t) b0 + 1] * fr;
        magnitudesDb[p] = juce::Decibels::gainToDecibels (mag, -60.0f);
    }
}

} // namespace tessera
