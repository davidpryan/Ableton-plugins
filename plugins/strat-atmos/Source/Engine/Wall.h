// 1.1 shoegaze wall: a stereo wash that sits after the delay and before the reverb.
//
//   input -> swell (auto volume swell that hides the pick attack)
//         -> four detuned, drifting doubles (Detune), all bent together by a slow whammy-style
//            pitch glide (Glide)
//         -> a long modulated FDN wash (Decay, Tone) with an octave-up pitch shifter in its feedback
//            path (Shimmer)
//         -> crossfade between the forward wash and the same wash played backwards in 400 ms
//            windows (Reverse)
//         -> mixed back with the dry signal (Mix).
//
// Glide only bends the wash, never the dry guitar, so the dry path gets no extra latency.
// Pure C++.
#pragma once
#include "Dsp.h"

namespace sa
{
// slow smooth random movement in -1..1
struct Drift
{
    Rng rng;
    float a = 0, b = 0, t = 0, inc = 0;
    void setup(double fs, float hz, uint32_t seed)
    {
        rng.s = seed * 2654435761u + 12345u;
        inc = hz / (float) fs;
        a = rng.next(); b = rng.next(); t = 0;
    }
    inline float next()
    {
        t += inc;
        if (t >= 1.0f) { t -= 1.0f; a = b; b = rng.next(); }
        const float s = t * t * (3.0f - 2.0f * t);
        return a + (b - a) * s;
    }
};

// Two-tap delay-line pitch shifter (crossfaded grains), used an octave up for the shimmer.
class OctaveShifter
{
public:
    void prepare(double fs)
    {
        win = (float) (0.045 * fs);
        dl.prepare((int) win + 8);
        reset();
    }
    void reset() { dl.reset(); phase = 0; }
    inline float process(float x)
    {
        dl.push(x);
        phase += 1.0f / win; // ratio 2: the read point closes in at one sample per sample
        if (phase >= 1.0f) phase -= 1.0f;
        float y = 0;
        for (int k = 0; k < 2; ++k)
        {
            float p = phase + 0.5f * (float) k;
            if (p >= 1.0f) p -= 1.0f;
            const float d = 1.0f + win * (1.0f - p);
            const float w = std::sin((float) kPi * p);
            y += w * w * dl.read(d);
        }
        return y;
    }

private:
    DelayLine dl;
    float win = 2000, phase = 0;
};

// Plays the input backwards in overlapping windows: each head reads a segment from newest to oldest.
class ReverseBuffer
{
public:
    void prepare(double fs, double segmentSeconds)
    {
        len = (float) (segmentSeconds * fs);
        dl.prepare((int) (2 * len) + 8);
        reset();
    }
    void reset() { dl.reset(); phase = 0; }
    inline float process(float x)
    {
        dl.push(x);
        phase += 1.0f / len;
        if (phase >= 1.0f) phase -= 1.0f;
        float y = 0;
        for (int k = 0; k < 2; ++k)
        {
            float p = phase + 0.5f * (float) k;
            if (p >= 1.0f) p -= 1.0f;
            // delay grows at two samples per sample, so the read point runs backwards in time
            const float d = 1.0f + 2.0f * len * p;
            const float w = std::sin((float) kPi * p);
            y += w * w * dl.read(d);
        }
        return y;
    }
    int latencySamples() const { return (int) len; }

private:
    DelayLine dl;
    float len = 19200, phase = 0;
};

struct WallSettings
{
    bool on = false;
    float mix = 0.5f, decay = 8, tone = 0.45f, detune = 0.4f, glide = 0, reverse = 0, shimmer = 0, swell = 0;
};

class ShoegazeWall
{
public:
    static constexpr int N = 8;
    static constexpr int kVoices = 4;
    static constexpr float kWash = 3.5f; // wash output gain, so Mix 50% sits a little above the dry level

    void prepare(double sampleRate)
    {
        fs = sampleRate;
        const double sc = fs / 48000.0;
        voiceDl.prepare((int) (0.09 * fs) + 8);
        for (int i = 0; i < N; ++i) lines[i].prepare((int) (6000 * sc) + 64);
        for (int i = 0; i < 4; ++i) diff[i].prepare((int) (1400 * sc) + 8);
        shifter.prepare(fs);
        for (auto& r : rev) r.prepare(fs, 0.4);
        for (int v = 0; v < kVoices; ++v) drift[v].setup(fs, 0.35f + 0.13f * (float) v, 17u + (uint32_t) v);
        glideDrift.setup(fs, 0.22f, 101u);
        mixS.setTime(fs, 0.03); mixS.snap(0);
        revS.setTime(fs, 0.05); revS.snap(st.reverse);
        detS.setTime(fs, 0.2); detS.snap(st.detune);
        glideS.setTime(fs, 0.2); glideS.snap(st.glide);
        shimS.setTime(fs, 0.05); shimS.snap(st.shimmer);
        fastAtt = (float) std::exp(-1.0 / (0.001 * fs));
        fastRel = (float) std::exp(-1.0 / (0.04 * fs));
        slowCoef = (float) std::exp(-1.0 / (0.12 * fs));
        duckStep = (float) (1.0 / (0.006 * fs));
        retrigLen = (int) (0.09 * fs);
        configured = false;
        configure(st);
        reset();
    }
    void reset()
    {
        voiceDl.reset();
        for (auto& l : lines) l.reset();
        for (auto& d : diff) d.reset();
        for (auto& d : damp) d.reset();
        inHp.reset(); shimHp.reset(); shimLp.reset();
        shifter.reset();
        for (auto& r : rev) r.reset();
        for (auto& p : lfo) p = 0;
        fastEnv = slowEnv = 0; swellGain = 1; ducking = false; retrig = 0;
        shimFb = 0; glidePhase = 0;
    }

    void configure(const WallSettings& s)
    {
        mixS.target = s.on ? s.mix : 0.0f;
        revS.target = s.reverse;
        detS.target = s.detune;
        glideS.target = s.glide;
        shimS.target = s.shimmer;
        // swell time: 0 = off, up to 1.6 s
        swellStep = s.swell > 0.001f ? (float) (1.0 / ((0.05 + 1.55 * std::pow((double) s.swell, 1.5)) * fs)) : 0.0f;
        const bool rebuild = !configured || s.decay != st.decay || s.tone != st.tone;
        st = s;
        if (!rebuild) return;
        configured = true;
        static const float base[N] = { 1777, 2137, 2459, 2803, 3163, 3511, 3889, 4211 };
        const float sc = 1.25f * (float) (fs / 48000.0);
        const float decaySec = clampf(s.decay, 0.5f, 60.0f);
        for (int i = 0; i < N; ++i)
        {
            len[i] = base[i] * sc;
            gain[i] = (float) std::pow(10.0, -3.0 * (len[i] / fs) / decaySec);
            damp[i].lowpass(fs, 1200.0 * std::pow(10.0, s.tone * 1.15));
        }
        static const float dbase[4] = { 173, 131, 433, 317 };
        for (int i = 0; i < 4; ++i) dlen[i] = dbase[i] * (float) (fs / 48000.0);
        inHp.highpass(fs, 150);
        shimHp.highpass(fs, 400);
        shimLp.lowpass(fs, 9000);
    }
    bool isActive() const { return st.on || mixS.cur > 1.0e-5; }

    inline void process(float& l, float& r)
    {
        const float m = mixS.next();
        if (m <= 1.0e-5f && !st.on) return;

        // ---- swell: on each new note, duck quickly to silence and ramp back up
        float x = 0.5f * (l + r);
        if (swellStep > 0.0f)
        {
            const float a = std::abs(x);
            fastEnv = a > fastEnv ? a + fastAtt * (fastEnv - a) : a + fastRel * (fastEnv - a);
            slowEnv = fastEnv + slowCoef * (slowEnv - fastEnv);
            if (retrig > 0) --retrig;
            if (retrig == 0 && fastEnv > 0.003f && fastEnv > 2.0f * slowEnv + 1.0e-4f)
            {
                ducking = true;
                retrig = retrigLen;
            }
            if (ducking) { swellGain -= duckStep; if (swellGain <= 0.0f) { swellGain = 0.0f; ducking = false; } }
            else swellGain = std::min(1.0f, swellGain + swellStep);
        }
        else swellGain = std::min(1.0f, swellGain + duckStep);
        const float sg = swellGain * swellGain * (3.0f - 2.0f * swellGain); // smooth S-curve
        l *= sg; r *= sg; x *= sg;

        // ---- detuned doubles with a shared glide
        voiceDl.push(x);
        const float det = detS.next(), gl = glideS.next();
        const float glide = glideDrift.next() * 0.7f + 0.3f * std::sin(2.0f * (float) kPi * glidePhase);
        glidePhase += 0.13f / (float) fs;
        if (glidePhase >= 1.0f) glidePhase -= 1.0f;
        static const float baseMs[kVoices] = { 26, 32, 39, 47 };
        float dl = 0, dr = 0;
        const float msToS = 0.001f * (float) fs;
        for (int v = 0; v < kVoices; ++v)
        {
            const float ms = baseMs[v] + det * 3.0f * drift[v].next() + gl * 12.0f * glide;
            const float y = voiceDl.read(ms * msToS);
            if (v % 2 == 0) { dl += y * (v == 0 ? 1.0f : 0.75f); dr += y * (v == 0 ? 0.0f : 0.25f); }
            else { dr += y * (v == 1 ? 1.0f : 0.75f); dl += y * (v == 1 ? 0.0f : 0.25f); }
        }
        dl *= 0.5f; dr *= 0.5f;

        // ---- wash FDN fed by the doubles plus the shimmer feedback
        const float shim = shimS.next();
        float in = inHp.process(0.5f * (dl + dr)) + shim * 0.9f * shimFb;
        for (int i = 0; i < 4; ++i)
        {
            const float d = diff[i].readInt((int) dlen[i] - 1);
            const float v = in + 0.65f * d;
            diff[i].push(v);
            in = d - 0.65f * v;
        }
        float o[N], sum = 0;
        const float modScale = (float) (fs / 48000.0);
        for (int i = 0; i < N; ++i)
        {
            lfo[i] += (0.11f + 0.047f * (float) i) / (float) fs;
            if (lfo[i] >= 1.0f) lfo[i] -= 1.0f;
            const float mod = 14.0f * std::sin(2.0f * (float) kPi * lfo[i]) * modScale;
            o[i] = damp[i].process(lines[i].read(len[i] + mod - 1.0f)) * gain[i];
            sum += o[i];
        }
        const float h = sum * (2.0f / N);
        for (int i = 0; i < N; ++i) lines[i].push((i % 2 == 0 ? in : -in) * 0.5f + o[i] - h);
        float wl = (o[0] - o[2] + o[4] - o[6] + 0.5f * (o[1] + o[5])) * 0.4f;
        float wr = (o[1] - o[3] + o[5] - o[7] + 0.5f * (o[2] + o[6])) * 0.4f;

        // octave-up shimmer, soft-limited so the loop can't run away
        if (shim > 1.0e-4f) shimFb = softClip(shimLp.process(shimHp.process(shifter.process(0.5f * (wl + wr)))) * 1.6f);
        else shimFb = 0;

        // ---- reverse
        const float rv = revS.next();
        const float rl = rev[0].process(wl), rr = rev[1].process(wr);
        wl = wl + rv * (rl * 1.15f - wl);
        wr = wr + rv * (rr * 1.15f - wr);

        // ---- mix: the wall thickens the dry signal rather than replacing it
        const float dry = 1.0f - 0.45f * m;
        l = dry * l + m * (kWash * wl + 0.45f * dl);
        r = dry * r + m * (kWash * wr + 0.45f * dr);
    }

private:
    double fs = 48000;
    WallSettings st;
    bool configured = false;
    DelayLine voiceDl, lines[N], diff[4];
    OnePole damp[N], inHp, shimHp, shimLp;
    OctaveShifter shifter;
    ReverseBuffer rev[2];
    Drift drift[kVoices], glideDrift;
    float len[N] {}, gain[N] {}, dlen[4] {}, lfo[N] {};
    Smoother mixS, revS, detS, glideS, shimS;
    float fastEnv = 0, slowEnv = 0, fastAtt = 0, fastRel = 0, slowCoef = 0;
    float swellGain = 1, swellStep = 0, duckStep = 0.01f;
    bool ducking = false;
    int retrig = 0, retrigLen = 4000;
    float shimFb = 0, glidePhase = 0;
};
} // namespace sa
