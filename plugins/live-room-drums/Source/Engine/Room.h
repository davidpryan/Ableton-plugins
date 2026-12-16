// The room mics: direct arrival, early reflections and an 8-line feedback delay network,
// then the "room crush" compressor. Pure C++.
#pragma once
#include "Dsp.h"

namespace lrd
{
class Room
{
public:
    void prepare(float sampleRate)
    {
        sr = sampleRate;
        const int maxD = (int) (0.25f * sr);
        inL.init(maxD); inR.init(maxD);
        for (auto& d : lines) d.init(maxD);
        reset();
        set(0.45f, 0.3f, 0.0f);
    }

    void reset()
    {
        inL.reset(); inR.reset();
        for (auto& d : lines) d.reset();
        for (auto& f : damp) f.reset();
        comp.reset();
        tiltL.reset(); tiltR.reset();
        hpL.reset(); hpR.reset();
    }

    // size 0..1, crush 0..1, tone -1..1
    void set(float size, float crush, float tone)
    {
        const float scale = 0.45f + 1.25f * size;
        static const float erL[6] = { 7.1f, 11.3f, 17.9f, 23.4f, 31.7f, 41.2f };
        static const float erR[6] = { 8.3f, 13.1f, 16.2f, 26.8f, 29.9f, 38.5f };
        for (int i = 0; i < 6; ++i)
        {
            tapL[i] = erL[i] * scale * 0.001f * sr;
            tapR[i] = erR[i] * scale * 0.001f * sr;
        }
        direct = (5.0f + 9.0f * size) * 0.001f * sr;
        static const float ms[8] = { 29.7f, 37.1f, 41.1f, 43.7f, 53.3f, 59.9f, 67.7f, 73.1f };
        const float rt60 = 0.22f + 1.7f * std::pow(size, 1.3f);
        for (int i = 0; i < 8; ++i)
        {
            len[i] = ms[i] * scale * 0.001f * sr;
            fb[i] = std::pow(10.0f, -3.0f * len[i] / (rt60 * sr));
            damp[i].set(3200.0f + 9000.0f * (tone * 0.5f + 0.5f) - 1500.0f * size, sr);
        }
        tiltL.set(tone * 0.8f, sr); tiltR.set(tone * 0.8f, sr);
        hpL.set(70.0f, 0.7f, sr); hpR.set(70.0f, 0.7f, sr);
        comp.setAmount(crush, sr, 1.0f, 90.0f + 120.0f * crush, 14.0f, -36.0f);
        crushDrive = 1.0f + crush * 1.5f;
        lateGain = 0.55f + 0.25f * size;
    }

    inline void process(float l, float r, float& outL, float& outR)
    {
        inL.push(l); inR.push(r);
        float eL = inL.read(direct) * 0.55f, eR = inR.read(direct * 1.07f) * 0.55f;
        static const float g[6] = { 0.62f, -0.5f, 0.44f, -0.36f, 0.3f, -0.24f };
        for (int i = 0; i < 6; ++i)
        {
            // cross-fed reflections give width
            eL += g[i] * ((i & 1) ? inR.read(tapL[i]) : inL.read(tapL[i]));
            eR += g[i] * ((i & 1) ? inL.read(tapR[i]) : inR.read(tapR[i]));
        }
        // FDN with a Householder matrix
        float o[8], sum = 0;
        for (int i = 0; i < 8; ++i) { o[i] = damp[i].tick(lines[i].read(len[i])) * fb[i]; sum += o[i]; }
        sum *= 0.25f; // 2/N
        const float inMono = (eL + eR) * 0.35f;
        float lateL = 0, lateR = 0;
        for (int i = 0; i < 8; ++i)
        {
            const float v = o[i] - sum + ((i & 1) ? eR : eL) * 0.3f + inMono * 0.1f;
            lines[i].push(v);
            if (i & 1) lateR += o[i]; else lateL += o[i];
        }
        float yL = eL + lateL * lateGain * 0.5f;
        float yR = eR + lateR * lateGain * 0.5f;
        hpL.tick(yL); hpR.tick(yR);
        yL = tiltL.tick(hpL.hp); yR = tiltR.tick(hpR.hp);
        if (comp.active)
        {
            const float gr = comp.gainFor(std::max(std::abs(yL), std::abs(yR)));
            yL = fastTanh(yL * gr * crushDrive) / crushDrive * 1.2f;
            yR = fastTanh(yR * gr * crushDrive) / crushDrive * 1.2f;
        }
        outL = yL; outR = yR;
    }

    float gainReductionDb() const { return comp.lastGr; }

private:
    float sr = 44100;
    DelayLine inL, inR, lines[8];
    OnePoleLP damp[8];
    float tapL[6] {}, tapR[6] {}, len[8] {}, fb[8] {}, direct = 100;
    float crushDrive = 1, lateGain = 0.6f;
    Compressor comp;
    Tilt tiltL, tiltR;
    Svf hpL, hpR;
};
} // namespace lrd
