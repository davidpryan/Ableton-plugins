#pragma once
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <vector>
#include <cmath>

// 8-line modulated feedback-delay-network reverb with input diffusion and predelay.
class FdnReverb
{
public:
    static constexpr int N = 8;
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (int i = 0; i < N; ++i) { line[i].assign ((size_t) (sr * 0.35), 0.f); lp[i] = 0.f; wr[i] = 0; }
        pre.assign ((size_t) (sr * 0.26) + 4, 0.f); preW = 0;
        const int ap[4] = { 142, 107, 379, 277 };
        for (int i = 0; i < 4; ++i) { apLen[i] = (int) (ap[i] * sr / 44100.0); apBuf[i].assign ((size_t) apLen[i], 0.f); apPos[i] = 0; }
        lfoPhase = 0;
        setParams (0.5f, 2.5f, 0.4f, 20.f);
        snapLengths();
    }
    // Clears the tails without touching allocations (safe on the audio thread).
    void reset()
    {
        for (int i = 0; i < N; ++i) { std::fill (line[i].begin(), line[i].end(), 0.f); lp[i] = 0.f; }
        std::fill (pre.begin(), pre.end(), 0.f);
        for (int i = 0; i < 4; ++i) std::fill (apBuf[i].begin(), apBuf[i].end(), 0.f);
    }

    void setParams (float size, float rt60, float damping, float predelayMs)
    {
        const double base[N] = { 1117, 1327, 1559, 1783, 2089, 2371, 2689, 3067 }; // samples @44.1k, mutually prime-ish
        float scale = 0.45f + 1.1f * size;
        for (int i = 0; i < N; ++i)
        {
            float len = (float) (base[i] * sr / 44100.0) * scale;
            tgtLen[i] = juce::jlimit (32.f, (float) line[i].size() - 64.f, len);
            gain[i] = std::pow (10.f, -3.f * (tgtLen[i] / (float) sr) / juce::jmax (0.1f, rt60));
        }
        dampCoef = juce::jlimit (0.02f, 0.98f, 1.f - damping * 0.9f);
        preSamp = juce::jlimit (0.f, (float) (pre.size() - 2), predelayMs * 0.001f * (float) sr);
    }

    void process (float inL, float inR, float& outL, float& outR)
    {
        // predelay (mono sum)
        pre[(size_t) preW] = 0.5f * (inL + inR);
        preSm += (preSamp - preSm) * 0.0005f; // glide instead of jumping (no clicks when automating)
        float rp = (float) preW - preSm; if (rp < 0) rp += (float) pre.size();
        int i0 = (int) rp; float f = rp - (float) i0; int i1 = (i0 + 1) % (int) pre.size();
        float x = pre[(size_t) i0] * (1.f - f) + pre[(size_t) i1] * f;
        preW = (preW + 1) % (int) pre.size();
        // diffusion
        for (int a = 0; a < 4; ++a)
        {
            float d = apBuf[a][(size_t) apPos[a]];
            float v = x - 0.6f * d;
            apBuf[a][(size_t) apPos[a]] = v;
            x = d + 0.6f * v;
            apPos[a] = (apPos[a] + 1) % apLen[a];
        }
        lfoPhase += 0.35f / (float) sr; if (lfoPhase > 1.f) lfoPhase -= 1.f;
        std::array<float, N> d;
        for (int i = 0; i < N; ++i)
        {
            smLen[i] += (tgtLen[i] - smLen[i]) * 0.0005f;
            float mod = 6.f * std::sin (6.2831853f * (lfoPhase * (1.f + 0.07f * (float) i) + 0.125f * (float) i));
            float rp2 = (float) wr[i] - (smLen[i] + mod);
            int sz = (int) line[i].size();
            while (rp2 < 0) rp2 += (float) sz;
            int a0 = (int) rp2; float fr = rp2 - (float) a0; int a1 = (a0 + 1) % sz;
            float s = line[i][(size_t) a0] * (1.f - fr) + line[i][(size_t) a1] * fr;
            lp[i] += dampCoef * (s - lp[i]);
            d[(size_t) i] = lp[i] * gain[i];
        }
        // Hadamard 8x8 (fast WHT), normalized
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h << 1)
                for (int j = i; j < i + h; ++j) { float a = d[(size_t) j], b = d[(size_t) (j + h)]; d[(size_t) j] = a + b; d[(size_t) (j + h)] = a - b; }
        const float k = 0.35355339f;
        for (int i = 0; i < N; ++i)
        {
            line[i][(size_t) wr[i]] = x * 0.5f + d[(size_t) i] * k;
            wr[i] = (wr[i] + 1) % (int) line[i].size();
        }
        outL = outR = 0;
        for (int i = 0; i < N; ++i) { float v = line[i][(size_t) ((wr[i] + (int) line[i].size() - 1) % (int) line[i].size())]; ((i & 1) ? outR : outL) += v; }
        outL *= 0.5f; outR *= 0.5f;
    }

private:
    double sr = 44100;
    std::array<std::vector<float>, N> line;
    std::array<float, N> lp {}, gain {}, tgtLen {}, smLen {};
    std::array<int, N> wr {};
    std::vector<float> pre; int preW = 0; float preSamp = 0, preSm = 0, dampCoef = 0.5f, lfoPhase = 0;
    std::array<std::vector<float>, 4> apBuf; int apLen[4] {}, apPos[4] {};
public:
    void snapLengths() { smLen = tgtLen; preSm = preSamp; }
};
