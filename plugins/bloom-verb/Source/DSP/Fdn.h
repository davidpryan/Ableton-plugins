#pragma once
#include "Primitives.h"

namespace bloom
{
/** 8-line feedback delay network: orthogonal Hadamard feedback, modulated delay lines,
    in-loop allpass diffusion, per-line high damping and bass-decay shaping. Energy preserving at gain 1. */
class Fdn
{
public:
    static constexpr int N = 8;

    void prepare (double sr, const float* baseMs, float maxScale)
    {
        sampleRate = sr; invSr = (float) (1.0 / sr);
        for (int i = 0; i < N; ++i)
        {
            base[i] = baseMs[i] * 0.001f * (float) sr;
            const int maxLen = (int) (base[i] * maxScale) + 256;
            line[i].init (maxLen);
            const int apLen = (int) (std::max (1.0f, (1.9f + 0.83f * (float) i)) * 0.001f * (float) sr);
            ap[i].init (apLen);
            curLen[i] = tgtLen[i] = base[i];
            gain[i] = 0.9f;
            phase[i] = 0.125f * (float) i + 0.03f * (float) (i * i);
            rate[i] = 0.17f + 0.113f * (float) i;
        }
        lowCoef = 1.0f - std::exp (-kTwoPi * 250.0f / (float) sr);
        lenSmooth = 1.0f - std::exp (-1.0f / (0.25f * (float) sr));
        gainSmooth = 1.0f - std::exp (-1.0f / (0.05f * (float) sr));
        clear();
    }

    void clear()
    {
        for (int i = 0; i < N; ++i) { line[i].clear(); ap[i].clear(); lpz[i] = loz[i] = 0; }
    }

    /** scale: delay-length multiplier; rt60: seconds (<=0 or >=1e5 means infinite); hold: 1 = lossless freeze */
    void setParams (float scale, float rt60, bool infinite, float diffusion, float modDepth01, float modRate01,
                    float hiDampHz, float bassMultiplier, float killGain, float tailAgeBend = 1.0f)
    {
        for (int i = 0; i < N; ++i)
        {
            tgtLen[i] = base[i] * scale;
            const float sec = tgtLen[i] / (float) sampleRate;
            float g = infinite ? 1.0f : std::pow (10.0f, -3.0f * sec / std::max (0.05f, rt60));
            g = std::pow (g, tailAgeBend);
            tgtGain[i] = std::min (g, 1.0f) * killGain;
        }
        const float apG = 0.15f + 0.55f * diffusion;
        for (int i = 0; i < N; ++i) ap[i].g = apG;
        modDepthSamples = modDepth01 * 0.0004f * (float) sampleRate * std::min (1.5f, 0.5f + scale * 0.5f); // up to ~0.4 ms
        modRateMul = 0.25f + 3.0f * modRate01;
        const float hz = infinite ? 20000.0f : hiDampHz;
        hiCoef = 1.0f - std::exp (-kTwoPi * clampf (hz, 200.0f, 20000.0f) / (float) sampleRate);
        bassAdd = infinite ? 0.0f : (bassMultiplier - 1.0f);
    }

    // Per-sample: inputs are fed into the loop; injL/injR are extra (shimmer) feedback sources
    inline void tick (float inL, float inR, float injL, float injR, float& outL, float& outR)
    {
        float v[N];
        float oL = 0, oR = 0;
        for (int i = 0; i < N; ++i)
        {
            curLen[i] += lenSmooth * (tgtLen[i] - curLen[i]);
            gain[i] += gainSmooth * (tgtGain[i] - gain[i]);
            phase[i] += rate[i] * modRateMul * invSr; if (phase[i] >= 1.0f) phase[i] -= 1.0f;
            const float d = line[i].read (std::max (4.0f, curLen[i] + modDepthSamples * fastSin (phase[i])));
            float y = ap[i].process (d);
            oL += sL[i] * y; oR += sR[i] * y;
            lpz[i] += hiCoef * (y - lpz[i]);
            float h = lpz[i];
            loz[i] += lowCoef * (h - loz[i]);
            h += bassAdd * loz[i];
            v[i] = flushDenormal (h * gain[i]);
        }
        // fast Walsh-Hadamard, orthonormal
        for (int s = 1; s < N; s <<= 1)
            for (int i = 0; i < N; i += s << 1)
                for (int j = i; j < i + s; ++j) { const float a = v[j], b = v[j + s]; v[j] = a + b; v[j + s] = a - b; }
        const float norm = 0.35355339f;
        for (int i = 0; i < N; ++i)
        {
            const float in = ((i & 1) ? (inR + injR) : (inL + injL)) * inSign[i];
            line[i].push (loopSat (v[i] * norm + in * 0.5f));
        }
        outL = oL * 0.3536f; outR = oR * 0.3536f;
    }

    float loopTimeSeconds (float scale) const { float s = 0; for (int i = 0; i < N; ++i) s += base[i]; return s / N * scale / (float) sampleRate; }

private:
    double sampleRate = 48000;
    float invSr = 1.0f / 48000.0f;
    DelayLine line[N]; Allpass ap[N];
    float base[N] {}, curLen[N] {}, tgtLen[N] {}, gain[N] {}, tgtGain[N] {}, lpz[N] {}, loz[N] {}, phase[N] {}, rate[N] {};
    float modDepthSamples = 0, modRateMul = 1, hiCoef = 1, lowCoef = 0.03f, bassAdd = 0, lenSmooth = 1e-4f, gainSmooth = 1e-3f;
    const float sL[N] = { 1, 1, -1, 1, -1, -1, 1, -1 };
    const float sR[N] = { 1, -1, 1, 1, -1, 1, -1, -1 };
    const float inSign[N] = { 1, 1, -1, -1, 1, 1, -1, -1 };
};

/** Dual-tap crossfading delay-line pitch shifter (granular, ~55 ms windows). */
class PitchShifter
{
public:
    void prepare (double sr)
    {
        W = 0.055f * (float) sr;
        d.init ((int) W + 16);
        phase = 0;
        clear();
    }
    void clear() { d.clear(); }
    void setSemitones (float st) { ratio = std::pow (2.0f, st / 12.0f); }
    inline float process (float x)
    {
        d.push (x);
        phase += (1.0f - ratio) / W;
        phase -= std::floor (phase);
        const float p2 = phase + 0.5f >= 1.0f ? phase - 0.5f : phase + 0.5f;
        const float s1 = std::sin (kPi * phase), s2 = std::sin (kPi * p2);
        return d.read (2.0f + phase * W) * s1 * s1 + d.read (2.0f + p2 * W) * s2 * s2;
    }
private:
    DelayLine d; float W = 2000, phase = 0, ratio = 2;
};
} // namespace bloom
