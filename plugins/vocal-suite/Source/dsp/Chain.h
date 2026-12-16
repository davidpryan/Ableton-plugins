#pragma once
// Building blocks for the Vocal Suite voice chain. Plain C++17, no JUCE.
// Everything here is allocation-free after prepare().

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace vs::dsp
{
constexpr double kPiD = 3.14159265358979323846;

inline float dbToLin (float db) { return std::exp (db * 0.11512925464970229f); }
inline float linToDb (float lin) { return 8.685889638065035f * std::log (std::max (lin, 1.0e-9f)); }

// One-pole smoother toward a target (per-sample)
struct Smooth
{
    float z = 0.0f, a = 0.0f;
    void setTime (float seconds, double sr) { a = seconds <= 0.0f ? 0.0f : std::exp (-1.0f / (float) (seconds * sr)); }
    float process (float target) { z = target + a * (z - target); return z; }
    void snap (float v) { z = v; }
};

// RBJ biquad, transposed direct form II
struct Biquad
{
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
    void reset() { z1 = z2 = 0.0f; }
    void copyCoeffsFrom (const Biquad& o) { b0 = o.b0; b1 = o.b1; b2 = o.b2; a1 = o.a1; a2 = o.a2; }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    void setCoeffs (double B0, double B1, double B2, double A0, double A1, double A2)
    {
        b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
        a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
    }
    static double clampF (double f, double sr) { return std::min (std::max (f, 10.0), sr * 0.45); }

    void setHighPass (double sr, double f, double q = 0.70710678)
    {
        f = clampF (f, sr);
        const double w = 2.0 * kPiD * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setCoeffs ((1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
    }
    void setBandPass (double sr, double f, double q)   // constant 0 dB peak gain
    {
        f = clampF (f, sr);
        const double w = 2.0 * kPiD * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setCoeffs (al, 0.0, -al, 1 + al, -2 * c, 1 - al);
    }
    void setPeak (double sr, double f, double q, double gainDb)
    {
        f = clampF (f, sr);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPiD * f / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q);
        setCoeffs (1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
    }
    void setHighShelf (double sr, double f, double gainDb, double slope = 0.8)
    {
        f = clampF (f, sr);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPiD * f / sr, c = std::cos (w), s = std::sin (w);
        const double al = s / 2.0 * std::sqrt ((A + 1.0 / A) * (1.0 / slope - 1.0) + 2.0);
        const double sq = 2.0 * std::sqrt (A) * al;
        setCoeffs (A * ((A + 1) + (A - 1) * c + sq), -2 * A * ((A - 1) + (A + 1) * c), A * ((A + 1) + (A - 1) * c - sq),
                   (A + 1) - (A - 1) * c + sq, 2 * ((A - 1) - (A + 1) * c), (A + 1) - (A - 1) * c - sq);
    }
    void setLowShelf (double sr, double f, double gainDb, double slope = 0.8)
    {
        f = clampF (f, sr);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double w = 2.0 * kPiD * f / sr, c = std::cos (w), s = std::sin (w);
        const double al = s / 2.0 * std::sqrt ((A + 1.0 / A) * (1.0 / slope - 1.0) + 2.0);
        const double sq = 2.0 * std::sqrt (A) * al;
        setCoeffs (A * ((A + 1) - (A - 1) * c + sq), 2 * A * ((A - 1) - (A + 1) * c), A * ((A + 1) - (A - 1) * c - sq),
                   (A + 1) + (A - 1) * c + sq, -2 * ((A - 1) + (A + 1) * c), (A + 1) + (A - 1) * c - sq);
    }
};

// First-order antiderivative-antialiased tanh
struct AdaaTanh
{
    float x1 = 0.0f;
    static float F (float x)
    {
        const float ax = std::abs (x);
        return ax + std::log1p (std::exp (-2.0f * ax)) - 0.69314718f;   // log(cosh(x))
    }
    float process (float x)
    {
        const float d = x - x1;
        float y;
        if (std::abs (d) < 1.0e-4f) y = std::tanh (0.5f * (x + x1));
        else y = (F (x) - F (x1)) / d;
        x1 = x;
        return y;
    }
    void reset() { x1 = 0.0f; }
};

// ------------------------------------------------------------------ opto compressor
// Peak-reduction style leveler: soft knee, program-dependent two-stage release
// (fast when reduction is brief, long tail after sustained reduction), like an opto cell.
class OptoComp
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { env = 0.0f; gr = 0.0f; mem = 0.0f; }
    void set (float peakReduction01, bool limitMode)
    {
        thrDb = -4.0f - 38.0f * std::clamp (peakReduction01, 0.0f, 1.0f);
        ratio = limitMode ? 12.0f : 3.5f;
        attack = limitMode ? 0.002f : 0.010f;
        active = peakReduction01 > 0.0005f;
    }
    // returns linear gain (<= 1) for a detector input sample; grDb is the current reduction
    float process (float detector)
    {
        const float a = std::abs (detector);
        const float envA = std::exp (-1.0f / (0.0015f * (float) sr));
        const float envR = std::exp (-1.0f / (0.060f * (float) sr));
        env = a > env ? a + envA * (env - a) : a + envR * (env - a);
        const float lvl = linToDb (env);
        const float over = lvl - thrDb;
        constexpr float knee = 10.0f;
        float eff = 0.0f;
        if (over > knee * 0.5f) eff = over;
        else if (over > -knee * 0.5f) eff = (over + knee * 0.5f) * (over + knee * 0.5f) / (2.0f * knee);
        const float target = active ? eff * (1.0f - 1.0f / ratio) : 0.0f;

        if (target > gr)
            gr += (target - gr) * (1.0f - std::exp (-1.0f / (attack * (float) sr)));
        else
        {
            const float rel = 0.060f + 0.90f * std::clamp (mem / 10.0f, 0.0f, 1.0f);
            gr += (target - gr) * (1.0f - std::exp (-1.0f / (rel * (float) sr)));
        }
        mem += (gr - mem) * (1.0f - std::exp (-1.0f / (2.0f * (float) sr)));
        return dbToLin (-gr);
    }
    float getReductionDb() const { return gr; }

private:
    double sr = 48000.0;
    float env = 0.0f, gr = 0.0f, mem = 0.0f;
    float thrDb = -10.0f, ratio = 3.5f, attack = 0.01f;
    bool active = false;
};

// ------------------------------------------------------------------ de-esser
// Split-band: the band-passed sibilance is subtracted in proportion to how far it
// exceeds a threshold, so everything outside the band stays untouched.
class DeEsser
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { bpL.reset(); bpR.reset(); bpDet.reset(); env = 0.0f; gr = 0.0f; }
    void set (float amount01, float freqHz)
    {
        amount = std::clamp (amount01, 0.0f, 1.0f);
        if (freqHz != lastFreq)
        {
            lastFreq = freqHz;
            bpL.setBandPass (sr, freqHz, 1.4); bpR.copyCoeffsFrom (bpL); bpDet.copyCoeffsFrom (bpL);
        }
        thrDb = -10.0f - 30.0f * amount;
        maxGr = 14.0f * amount;
    }
    void process (float& l, float& r)
    {
        const float bl = bpL.process (l), br = bpR.process (r);
        const float d = std::abs (bpDet.process (0.5f * (l + r)));
        const float a = std::exp (-1.0f / (0.0003f * (float) sr)), rl = std::exp (-1.0f / (0.030f * (float) sr));
        env = d > env ? d + a * (env - d) : d + rl * (env - d);
        float target = 0.0f;
        if (amount > 0.0005f)
            target = std::min (maxGr, std::max (0.0f, linToDb (env) - thrDb) * 0.8f);
        const float c = target > gr ? std::exp (-1.0f / (0.001f * (float) sr)) : std::exp (-1.0f / (0.025f * (float) sr));
        gr = target + c * (gr - target);
        const float g = dbToLin (-gr);
        l -= (1.0f - g) * bl;
        r -= (1.0f - g) * br;
    }
    float getReductionDb() const { return gr; }

private:
    double sr = 48000.0;
    Biquad bpL, bpR, bpDet;
    float lastFreq = -1.0f, amount = 0.0f, thrDb = -20.0f, maxGr = 0.0f, env = 0.0f, gr = 0.0f;
};

// ------------------------------------------------------------------ tape-style warmth
class Warmth
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset() { satL.reset(); satR.reset(); dcL = dcR = 0.0f; dcInL = dcInR = 0.0f; bumpL.reset(); bumpR.reset(); }
    void set (float amount01)
    {
        amount = std::clamp (amount01, 0.0f, 1.0f);
        drive = 1.0f + 3.5f * amount;
        bias = 0.12f * amount;
        wet = std::min (1.0f, amount * 2.0f);
        bumpL.setLowShelf (sr, 140.0, 2.0 * amount); bumpR.copyCoeffsFrom (bumpL);
        comp = 1.0f / std::sqrt (drive);
    }
    void process (float& l, float& r)
    {
        if (amount < 0.0005f) return;
        l = one (l, satL, dcL, dcInL, bumpL);
        r = one (r, satR, dcR, dcInR, bumpR);
    }
private:
    float one (float x, AdaaTanh& s, float& dc, float& dcIn, Biquad& bump)
    {
        const float y = s.process (drive * x + bias) * comp;
        // DC blocker (removes the offset the bias creates)
        const float yb = y - dcIn + 0.9985f * dc;
        dcIn = y; dc = yb;
        return bump.process (x + wet * (yb - x));
    }
    double sr = 48000.0;
    AdaaTanh satL, satR;
    Biquad bumpL, bumpR;
    float amount = 0.0f, drive = 1.0f, bias = 0.0f, wet = 0.0f, comp = 1.0f;
    float dcL = 0, dcR = 0, dcInL = 0, dcInR = 0;
};

// ------------------------------------------------------------------ delay line helpers
class DelayLine
{
public:
    void init (int maxSamples)
    {
        int n = 1; while (n < maxSamples + 4) n <<= 1;
        buf.assign ((size_t) n, 0.0f); mask = n - 1; w = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); w = 0; }
    void push (float x) { buf[(size_t) (w & mask)] = x; ++w; }
    // d = delay in samples (>= 1) relative to the last pushed sample
    float read (float d) const
    {
        const float pos = (float) (w - 1) - d;
        const int64_t i = (int64_t) std::floor (pos);
        const float t = pos - (float) i;
        const float xm1 = at (i - 1), x0 = at (i), x1 = at (i + 1), x2 = at (i + 2);
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }
    float readInt (int d) const { return at ((int64_t) (w - 1) - d); }
    int size() const { return mask + 1; }
private:
    float at (int64_t i) const { return buf[(size_t) (i & mask)]; }
    std::vector<float> buf;
    int mask = 0;
    int64_t w = 0;
};

// ------------------------------------------------------------------ doubler
// Two detuned, drifting, delayed copies spread left and right: a natural double-track.
class Doubler
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& d : line) d.init ((int) (0.08 * sr));
        lpA = std::exp (-2.0f * (float) kPiD * 6500.0f / (float) sr);
        hp[0].setHighPass (sr, 160.0); hp[1] = hp[0];
        reset();
    }
    void reset()
    {
        for (auto& d : line) d.clear();
        for (auto& v : voice) v = Voice {};
        voice[0].rng = 0x9e3779b9u; voice[1].rng = 0x85ebca6bu;
        lpZ[0] = lpZ[1] = 0.0f;
        hp[0].reset(); hp[1].reset();
    }
    void set (float spread01, float drift01)
    {
        spread = std::clamp (spread01, 0.0f, 1.0f);
        depthMs = 0.25f + 1.9f * std::clamp (drift01, 0.0f, 1.0f);
    }
    // mid in -> adds doubles into l and r (gain applied by caller via level)
    void process (float mid, float level, float& outL, float& outR)
    {
        float v[2];
        for (int i = 0; i < 2; ++i)
        {
            auto& s = voice[i];
            if (--s.counter <= 0)
            {
                s.rng = s.rng * 1664525u + 1013904223u;
                s.target = (float) (s.rng >> 8) * (1.0f / 16777216.0f) * 2.0f - 1.0f;
                s.counter = (int) ((0.30 + 0.25 * i) * sr);
            }
            s.smooth += (s.target - s.smooth) * (1.0f - std::exp (-1.0f / (0.22f * (float) sr)));
            line[i].push (hp[i].process (mid));
            const float baseMs = i == 0 ? 15.0f : 26.0f;
            const float d = (baseMs + depthMs * s.smooth) * 0.001f * (float) sr;
            float x = line[i].read (std::max (2.0f, d));
            lpZ[i] = x + lpA * (lpZ[i] - x);   // darken the doubles slightly
            v[i] = lpZ[i];
        }
        // pan: voice 0 left-ish, voice 1 right-ish (equal-power)
        const float p = 0.5f + 0.5f * spread;       // how far voice 0 goes left (0.5 = centre, 1 = hard)
        const float a0 = std::sqrt (p), b0 = std::sqrt (1.0f - p);
        outL += level * (a0 * v[0] + b0 * v[1]);
        outR += level * (b0 * v[0] + a0 * v[1]);
    }
private:
    struct Voice { float target = 0, smooth = 0; int counter = 0; uint32_t rng = 1; };
    double sr = 48000.0;
    std::array<DelayLine, 2> line;
    std::array<Voice, 2> voice;
    std::array<Biquad, 2> hp;
    float lpZ[2] = { 0, 0 }, lpA = 0.0f;
    float spread = 0.7f, depthMs = 1.0f;
};

// ------------------------------------------------------------------ plate reverb (Dattorro topology)
class PlateReverb
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        const float k = (float) sr / 29761.0f;
        auto sc = [k] (int n) { return std::max (2, (int) std::lround ((float) n * k)); };
        preDelay.init ((int) (0.12 * sr));
        const int inLen[4] = { 142, 107, 379, 277 };
        for (int i = 0; i < 4; ++i) { inAp[i].init (sc (inLen[i])); inApLen[i] = sc (inLen[i]); }
        const int apLen[4] = { 672, 908, 1800, 2656 };
        const int dlLen[4] = { 4453, 4217, 3720, 3163 };
        for (int i = 0; i < 4; ++i)
        {
            tankAp[i].init (sc (apLen[i]) + 64);  tankApLen[i] = sc (apLen[i]);
            tankDl[i].init (sc (dlLen[i]) + 4);   tankDlLen[i] = sc (dlLen[i]);
        }
        modDepth = 8.0f * k;
        lfoInc = 2.0 * kPiD * 0.8 / sr;
        reset();
    }
    void reset()
    {
        preDelay.clear();
        for (auto& d : inAp) d.clear();
        for (auto& d : tankAp) d.clear();
        for (auto& d : tankDl) d.clear();
        bwZ = 0; dampZ[0] = dampZ[1] = 0; fbL = fbR = 0; duckEnv = 0; lfo = 0;
    }
    void set (float decay01, float preDelayMs, float duck01, float damping01 = 0.45f)
    {
        decay = 0.35f + 0.58f * std::clamp (decay01, 0.0f, 1.0f);
        preSamples = std::clamp (preDelayMs, 0.0f, 100.0f) * 0.001f * (float) sr;
        duck = std::clamp (duck01, 0.0f, 1.0f);
        damp = std::clamp (damping01, 0.0f, 0.95f);
    }
    // input: mono; returns stereo wet
    void process (float in, float duckSource, float& wl, float& wr)
    {
        const float ea = std::exp (-1.0f / (0.004f * (float) sr)), er = std::exp (-1.0f / (0.20f * (float) sr));
        const float da = std::abs (duckSource);
        duckEnv = da > duckEnv ? da + ea * (duckEnv - da) : da + er * (duckEnv - da);

        preDelay.push (in);
        float x = preSamples < 1.0f ? in : preDelay.read (preSamples);
        bwZ += 0.9995f * (x - bwZ);
        x = bwZ;
        const float g[4] = { 0.75f, 0.75f, 0.625f, 0.625f };
        for (int i = 0; i < 4; ++i) x = allpass (inAp[i], inApLen[i], g[i], x);

        // Left tank (fed by the right tank's tail), then right tank
        const float modA = modDepth * std::sin ((float) lfo), modB = modDepth * std::sin ((float) lfo + 1.7f);
        lfo += lfoInc; if (lfo > 2.0 * kPiD) lfo -= 2.0 * kPiD;

        float l = x + decay * fbR;
        l = modAllpass (tankAp[0], tankApLen[0], 0.7f, l, modA);
        tankDl[0].push (l);
        float l2 = tankDl[0].readInt (tankDlLen[0]);
        dampZ[0] = (1.0f - damp) * l2 + damp * dampZ[0];
        l2 = allpass (tankAp[2], tankApLen[2], -0.5f, dampZ[0] * decay);
        tankDl[2].push (l2);
        fbL = tankDl[2].readInt (tankDlLen[2]);

        float r = x + decay * fbL;
        r = modAllpass (tankAp[1], tankApLen[1], 0.7f, r, modB);
        tankDl[1].push (r);
        float r2 = tankDl[1].readInt (tankDlLen[1]);
        dampZ[1] = (1.0f - damp) * r2 + damp * dampZ[1];
        r2 = allpass (tankAp[3], tankApLen[3], -0.5f, dampZ[1] * decay);
        tankDl[3].push (r2);
        fbR = tankDl[3].readInt (tankDlLen[3]);

        const float k = (float) sr / 29761.0f;
        auto tap = [k] (const DelayLine& d, int n) { return d.readInt (std::max (1, (int) std::lround ((float) n * k))); };
        float outL = tap (tankDl[1], 266) + tap (tankDl[1], 2974) - tap (tankAp[3], 1913) + tap (tankDl[3], 1996)
                   - tap (tankDl[0], 1990) - tap (tankAp[2], 187) - tap (tankDl[2], 1066);
        float outR = tap (tankDl[0], 353) + tap (tankDl[0], 3627) - tap (tankAp[2], 1228) + tap (tankDl[2], 2673)
                   - tap (tankDl[1], 2111) - tap (tankAp[3], 335) - tap (tankDl[3], 121);
        const float duckGain = 1.0f - 0.75f * duck * std::min (1.0f, duckEnv * 3.0f);
        wl = outL * 0.45f * duckGain;
        wr = outR * 0.45f * duckGain;
    }
private:
    // Schroeder allpass: w[n] = x + k*w[n-D]; y = -k*w[n] + w[n-D]
    static float allpass (DelayLine& d, int len, float k, float x)
    {
        const float del = d.readInt (len - 1 < 1 ? 1 : len - 1);
        const float w = x + k * del;
        d.push (w);
        return -k * w + del;
    }
    static float modAllpass (DelayLine& d, int len, float k, float x, float mod)
    {
        const float del = d.read (std::max (2.0f, (float) len - 1.0f + mod));
        const float w = x + k * del;
        d.push (w);
        return -k * w + del;
    }
    double sr = 48000.0;
    DelayLine preDelay;
    std::array<DelayLine, 4> inAp, tankAp, tankDl;
    int inApLen[4] = {}, tankApLen[4] = {}, tankDlLen[4] = {};
    float bwZ = 0, dampZ[2] = { 0, 0 }, fbL = 0, fbR = 0, duckEnv = 0;
    float decay = 0.6f, preSamples = 0, duck = 0, damp = 0.45f, modDepth = 8.0f;
    double lfo = 0, lfoInc = 0;
};

// ------------------------------------------------------------------ tempo-synced ping-pong delay
class PingPongDelay
{
public:
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        for (auto& d : line) d.init ((int) (3.0 * sr));
        reset();
    }
    void reset()
    {
        for (auto& d : line) d.clear();
        lpZ[0] = lpZ[1] = 0; hpZ[0] = hpZ[1] = 0; timeSmooth = -1.0f;
    }
    void set (float beats, double bpm, float feedback01)
    {
        targetSamples = (float) (60.0 / std::max (20.0, bpm) * (double) beats * sr);
        targetSamples = std::clamp (targetSamples, 8.0f, (float) (2.9 * sr));
        feedback = std::clamp (feedback01, 0.0f, 0.92f);
        if (timeSmooth < 0.0f) timeSmooth = targetSamples;
    }
    void process (float in, float& wl, float& wr)
    {
        timeSmooth += (targetSamples - timeSmooth) * 0.0005f;
        const float a = line[0].read (timeSmooth), b = line[1].read (timeSmooth);
        // feedback path: low-pass (tape-ish) and high-pass (keeps it out of the mud)
        const float lpC = 0.55f, hpC = 0.015f;
        float fa = b * feedback, fb = a * feedback;
        lpZ[0] += lpC * (fa - lpZ[0]); lpZ[1] += lpC * (fb - lpZ[1]);
        hpZ[0] += hpC * (lpZ[0] - hpZ[0]); hpZ[1] += hpC * (lpZ[1] - hpZ[1]);
        line[0].push (in + (lpZ[0] - hpZ[0]));
        line[1].push (lpZ[1] - hpZ[1]);
        wl = a; wr = b;
    }
private:
    double sr = 48000.0;
    std::array<DelayLine, 2> line;
    float lpZ[2] = { 0, 0 }, hpZ[2] = { 0, 0 };
    float targetSamples = 1000.0f, timeSmooth = -1.0f, feedback = 0.3f;
};
} // namespace vs::dsp
