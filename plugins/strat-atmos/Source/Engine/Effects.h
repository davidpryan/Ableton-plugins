// Post-amp ambience: tremolo, stereo chorus, modulated stereo delay and an FDN reverb. Pure C++.
#pragma once
#include "Dsp.h"

namespace sa
{
// ---------------------------------------------------------------- tremolo (mono, before the stereo effects)
class Tremolo
{
public:
    void prepare(double sampleRate) { fs = sampleRate; phase = 0; depthS.setTime(fs, 0.02); depthS.snap(0); }
    void reset() { phase = 0; }
    void set(bool on, float rateHz, float depth01) { inc = rateHz / (float) fs; depthS.target = on ? depth01 : 0.0f; }
    inline float process(float x)
    {
        const float d = depthS.next();
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;
        if (d <= 1.0e-5f) return x;
        // optical-style: a sine bent towards the bottom so the dips are shorter than the peaks
        const float s = 0.5f + 0.5f * std::sin(2.0f * (float) kPi * phase);
        const float shaped = s * s * (3.0f - 2.0f * s);
        return x * (1.0f - d * (1.0f - shaped));
    }

private:
    double fs = 48000;
    float phase = 0, inc = 0;
    Smoother depthS;
};

// ---------------------------------------------------------------- stereo chorus (mono in, stereo out)
class Chorus
{
public:
    void prepare(double sampleRate)
    {
        fs = sampleRate;
        dl.prepare((int) (0.05 * fs));
        mixS.setTime(fs, 0.03); mixS.snap(0);
        phase = 0;
    }
    void reset() { dl.reset(); }
    void set(bool on, float rateHz, float depth01, float mix01)
    {
        inc = rateHz / (float) fs;
        depthMs = 0.3f + 4.5f * depth01;
        mixS.target = on ? mix01 : 0.0f;
    }
    inline void process(float x, float& l, float& r)
    {
        dl.push(x);
        const float m = mixS.next();
        phase += inc;
        if (phase >= 1.0f) phase -= 1.0f;
        if (m <= 1.0e-5f) { l = r = x; return; }
        const float base = 7.0f;
        const float pl = std::sin(2.0f * (float) kPi * phase);
        const float pr = std::sin(2.0f * (float) kPi * (phase + 0.25f));
        const float wl = dl.read((base + depthMs * (0.5f + 0.5f * pl)) * 0.001f * (float) fs);
        const float wr = dl.read((base + depthMs * (0.5f + 0.5f * pr)) * 0.001f * (float) fs);
        // equal-ish power blend, so mix 50% is the classic chorus
        const float dry = std::cos(m * 0.5f * (float) kPi * 0.85f);
        const float wet = std::sin(m * 0.5f * (float) kPi);
        l = dry * x + wet * wl;
        r = dry * x + wet * wr;
    }

private:
    double fs = 48000;
    DelayLine dl;
    Smoother mixS;
    float phase = 0, inc = 0, depthMs = 2;
};

// ---------------------------------------------------------------- stereo delay
class StereoDelay
{
public:
    void prepare(double sampleRate)
    {
        fs = sampleRate;
        dlL.prepare((int) (2.2 * fs));
        dlR.prepare((int) (2.2 * fs));
        timeS.setTime(fs, 0.25);
        timeS.snap((float) (0.38 * fs));
        mixS.setTime(fs, 0.03); mixS.snap(0);
        reset();
    }
    void reset() { dlL.reset(); dlR.reset(); lpL.reset(); lpR.reset(); hpL.reset(); hpR.reset(); phase = 0; }
    void set(bool on, float timeSeconds, float feedback01, float tone01, float mod01, bool pingPong, float mix01)
    {
        timeS.target = clampf(timeSeconds, 0.005f, 2.0f) * (float) fs;
        fb = clampf(feedback01, 0.0f, 0.95f);
        const double lpHz = 1500.0 * std::pow(10.0, tone01 * 1.0); // 1.5 k .. 15 k
        lpL.lowpass(fs, lpHz); lpR.lowpass(fs, lpHz);
        hpL.highpass(fs, 80); hpR.highpass(fs, 80);
        modDepth = mod01 * 0.0025f * (float) fs; // up to 2.5 ms of wow
        pp = pingPong;
        mixS.target = on ? mix01 : 0.0f;
        active = on;
    }
    bool isActive() const { return active; }
    inline void process(float& l, float& r)
    {
        const float m = mixS.next();
        const float t = timeS.next();
        phase += 0.6f / (float) fs;
        if (phase >= 1.0f) phase -= 1.0f;
        const float mod = modDepth * (0.5f + 0.5f * std::sin(2.0f * (float) kPi * phase));
        const float dL = std::max(1.0f, t + mod), dR = std::max(1.0f, t + mod * 0.85f);
        const float yl = dlL.read(dL - 1), yr = dlR.read(dR - 1);
        const float fl = softClip(hpL.process(lpL.process(yl)) * fb * 1.05f) / 1.05f;
        const float fr = softClip(hpR.process(lpR.process(yr)) * fb * 1.05f) / 1.05f;
        if (pp)
        {
            dlL.push(0.5f * (l + r) + fr);
            dlR.push(fl);
        }
        else
        {
            dlL.push(l + fl);
            dlR.push(r + fr);
        }
        l += m * yl;
        r += m * yr;
    }

private:
    double fs = 48000;
    DelayLine dlL, dlR;
    OnePole lpL, lpR, hpL, hpR;
    Smoother timeS, mixS;
    float fb = 0.3f, modDepth = 0, phase = 0;
    bool pp = false, active = false;
};

// ---------------------------------------------------------------- reverb: 8-line feedback delay network
class Reverb
{
public:
    static constexpr int N = 8;
    void prepare(double sampleRate)
    {
        fs = sampleRate;
        const double scale = fs / 48000.0;
        for (int i = 0; i < N; ++i) lines[i].prepare((int) (6000 * scale) + 64);
        for (int i = 0; i < 4; ++i) diff[i].prepare((int) (1200 * scale) + 8);
        pre.prepare((int) (0.25 * fs) + 8);
        mixS.setTime(fs, 0.03); mixS.snap(0);
        reset();
        configured = false;
    }
    void reset()
    {
        for (auto& l : lines) l.reset();
        for (auto& d : diff) d.reset();
        pre.reset();
        for (auto& d : damp) d.reset();
        inHp.reset();
        for (auto& p : lfo) p = 0;
    }
    void set(bool on, float decaySec, float size01, float predelayMs, float tone01, float mix01)
    {
        mixS.target = on ? mix01 : 0.0f;
        active = on;
        if (configured && decaySec == decay && size01 == size && tone01 == tone) { preSamples = predelayMs * 0.001f * (float) fs; return; }
        configured = true;
        decay = decaySec; size = size01; tone = tone01;
        preSamples = predelayMs * 0.001f * (float) fs;
        static const float base[N] = { 1031, 1327, 1523, 1801, 2063, 2339, 2617, 2903 };
        const float sc = (0.35f + 1.65f * size01) * (float) (fs / 48000.0);
        for (int i = 0; i < N; ++i)
        {
            len[i] = base[i] * sc;
            const double g = std::pow(10.0, -3.0 * (len[i] / fs) / std::max(0.1f, decaySec));
            gain[i] = (float) g;
            // high-frequency decay shorter than low: tone sets the damping corner
            damp[i].lowpass(fs, 1500.0 * std::pow(10.0, tone01 * 1.1));
        }
        static const float dbase[4] = { 142, 107, 379, 277 };
        for (int i = 0; i < 4; ++i) dlen[i] = std::max(4.0f, dbase[i] * (0.6f + 0.8f * size01) * (float) (fs / 48000.0));
        inHp.highpass(fs, 120);
    }
    bool isActive() const { return active; }

    inline void process(float& l, float& r)
    {
        const float m = mixS.next();
        if (m <= 1.0e-5f && !active) return;
        pre.push(inHp.process(0.5f * (l + r)));
        float x = preSamples >= 1.0f ? pre.read(preSamples - 1.0f) : pre.readInt(0);
        // input diffusion
        for (int i = 0; i < 4; ++i)
        {
            const float d = diff[i].readInt((int) dlen[i] - 1);
            const float v = x + 0.62f * d;
            diff[i].push(v);
            x = d - 0.62f * v;
        }
        float o[N], sum = 0;
        for (int i = 0; i < N; ++i)
        {
            lfo[i] += (0.07f + 0.031f * i) / (float) fs;
            if (lfo[i] >= 1.0f) lfo[i] -= 1.0f;
            const float mod = 6.0f * std::sin(2.0f * (float) kPi * lfo[i]) * (float) (fs / 48000.0);
            o[i] = damp[i].process(lines[i].read(len[i] + mod - 1.0f)) * gain[i];
            sum += o[i];
        }
        const float h = sum * (2.0f / N); // Householder reflection
        for (int i = 0; i < N; ++i) lines[i].push((i % 2 == 0 ? x : -x) * 0.5f + o[i] - h);
        const float wl = (o[0] - o[2] + o[4] - o[6] + 0.5f * (o[1] + o[5])) * 0.45f;
        const float wr = (o[1] - o[3] + o[5] - o[7] + 0.5f * (o[2] + o[6])) * 0.45f;
        const float dry = std::cos(m * 0.5f * (float) kPi * 0.7f);
        l = dry * l + m * wl;
        r = dry * r + m * wr;
    }

private:
    double fs = 48000;
    DelayLine lines[N], diff[4], pre;
    OnePole damp[N], inHp;
    float len[N] {}, gain[N] {}, dlen[4] {}, lfo[N] {};
    float preSamples = 0, decay = 0, size = 0, tone = 0;
    Smoother mixS;
    bool configured = false, active = false;
};
} // namespace sa
