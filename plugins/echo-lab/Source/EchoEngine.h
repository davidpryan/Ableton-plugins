#pragma once
// Echo Lab DSP engine. Header-only and JUCE-free so it can be unit-tested on its own.
//
// Signal flow per channel:
//   input -> [gate on send] -> delay line (Hermite read, modulated) -> [stutter/glitch]
//         -> loop filters (low cut / high cut) -> style colour (tape / BBD / analog / digital)
//         -> pitch stage (pitch per repeat, reverse, random jumps) -> wet + feedback
// The wet signal is then ducked and gated, then mixed with the dry signal.
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace echo
{
constexpr float kPi = 3.14159265358979f;

enum Style { Digital = 0, Tape, BBD, Analog, NumStyles };
enum Mode { Stereo = 0, PingPong, Dual, Rhythm, MultiTap, SpaceEcho, Dub, NumModes };
constexpr int kMaxTaps = 8;

// Sync divisions, in quarter-note beats.
struct Division { const char* name; float beats; };
inline const std::array<Division, 14>& divisions()
{
    static const std::array<Division, 14> d = {{
        { "1/32", 0.125f }, { "1/16T", 1.f / 6.f }, { "1/16", 0.25f }, { "1/16.", 0.375f },
        { "1/8T", 1.f / 3.f }, { "1/8", 0.5f }, { "1/8.", 0.75f }, { "1/4T", 2.f / 3.f },
        { "1/4", 1.f }, { "1/4.", 1.5f }, { "1/2T", 4.f / 3.f }, { "1/2", 2.f }, { "1/2.", 3.f }, { "1 bar", 4.f } }};
    return d;
}

// Rhythm echo patterns: up to 4 taps at multiples of the base time, each with a level and a pan.
struct RhythmTap { float mult, gain, pan; };
struct RhythmPattern { const char* name; int taps; std::array<RhythmTap, 4> t; };
inline const std::array<RhythmPattern, 8>& rhythmPatterns()
{
    static const std::array<RhythmPattern, 8> p = {{
        { "Triple",  3, {{ { 1.f, 1.f, -0.6f }, { 2.f, 0.8f, 0.6f }, { 3.f, 0.6f, 0.f }, { 0.f, 0.f, 0.f } }} },
        { "Dotted",  3, {{ { 0.75f, 1.f, -0.5f }, { 1.5f, 0.8f, 0.5f }, { 2.25f, 0.6f, -0.3f }, { 0.f, 0.f, 0.f } }} },
        { "Gallop",  4, {{ { 0.5f, 1.f, -0.4f }, { 0.75f, 0.9f, 0.4f }, { 1.5f, 0.7f, -0.2f }, { 2.f, 0.6f, 0.2f } }} },
        { "Skip",    3, {{ { 1.f, 1.f, -0.7f }, { 1.5f, 0.8f, 0.7f }, { 2.5f, 0.6f, -0.3f }, { 0.f, 0.f, 0.f } }} },
        { "Hold-Up", 3, {{ { 0.5f, 0.6f, 0.f }, { 1.f, 1.f, 0.f }, { 1.5f, 0.6f, 0.f }, { 0.f, 0.f, 0.f } }} },
        { "Bounce",  4, {{ { 1.f, 1.f, -0.8f }, { 1.333f, 0.7f, 0.8f }, { 2.f, 0.8f, -0.5f }, { 2.333f, 0.5f, 0.5f } }} },
        { "Waltz",   3, {{ { 1.f, 1.f, -0.5f }, { 2.f, 0.85f, 0.5f }, { 3.f, 0.7f, -0.5f }, { 0.f, 0.f, 0.f } }} },
        { "Cascade", 4, {{ { 0.25f, 0.5f, -0.5f }, { 0.5f, 0.6f, 0.5f }, { 0.75f, 0.8f, -0.5f }, { 1.f, 1.f, 0.5f } }} },
    }};
    return p;
}

inline float softClip (float x)
{
    const float a = std::fabs (x);
    if (a < 0.8f) return x;
    const float s = x < 0.f ? -1.f : 1.f;
    return s * (0.8f + 0.4f * std::tanh ((a - 0.8f) / 0.4f));
}
// Unity small-signal gain saturator; g > 1 compresses harder.
inline float sat (float x, float g) { return std::tanh (x * g) / g; }

struct Params
{
    float timeMs = 350.f;
    bool sync = true;
    float beats = 0.5f;           // sync division in quarter notes
    float feedback = 0.4f;        // 0..1.1
    float mix = 0.35f;
    float outDb = 0.f;
    int style = Tape, mode = Stereo, pattern = 0;
    float ratio = 1.f;            // right-channel time ratio in Dual mode
    float lowcut = 80.f, highcut = 9000.f;
    float drive = 0.25f, age = 0.3f, modRate = 0.6f, modDepth = 0.2f, width = 1.f;
    float duck = 0.f, duckRelMs = 250.f;
    bool freeze = false;
    float pitch = 0.f;            // semitones per repeat
    bool reverse = false;
    float random = 0.f, glitch = 0.f;
    bool gateOn = false;
    uint32_t gateBits = 0xFFFFu;  // bit i = step i open
    int gateLen = 16;
    float gateBeats = 0.25f, gateDepth = 1.f, gateAtkMs = 2.f, gateRelMs = 15.f;
    int gateTarget = 0;           // 0 = delay send, 1 = wet output
    // multi-tap mode: N taps at k^(1+0.35*spread) times the base time, level slope by tilt (-1 rising .. +1 falling)
    int taps = 4; float tapSpread = 0.f, tapTilt = 0.f;
    // space-echo mode: three heads at 1x, 2x, 3x (bit mask, 1 = head 1), plus a small spring-style reverb
    int heads = 0b011; float spaceVerb = 0.25f;
    // frequency shifter in the loop: every repeat moves by this many Hz (0 = off)
    float shiftHz = 0.f;
    // dub mode: resonant low-pass in the feedback loop
    float dubFreq = 1200.f, dubRes = 0.35f;
    // vocal throw: while held (or for throwMs after the rising edge) the send opens, feedback is raised to
    // at least throwFb and the wet gets +3 dB. throwOnly keeps the send closed the rest of the time.
    bool throwHeld = false, throwOnly = false;
    float throwMs = 1000.f, throwDb = 0.f, throwFb = 0.6f;
    double bpm = 120.0, ppq = -1.0;
    bool hostPlaying = false;
};

class Biquad
{
public:
    void reset() { z1 = z2 = 0.f; }
    void lowpass (double sr, double fc, double q = 0.70710678) { design (sr, fc, q, false); }
    void highpass (double sr, double fc, double q = 0.70710678) { design (sr, fc, q, true); }
    float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
private:
    void design (double sr, double fc, double q, bool hp)
    {
        fc = std::min (std::max (fc, 10.0), sr * 0.45);
        const double w = 2.0 * 3.14159265358979 * fc / sr, c = std::cos (w), al = std::sin (w) / (2.0 * q), a0 = 1.0 + al;
        const double nb0 = hp ? (1.0 + c) * 0.5 : (1.0 - c) * 0.5, nb1 = hp ? -(1.0 + c) : (1.0 - c);
        b0 = (float) (nb0 / a0); b1 = (float) (nb1 / a0); b2 = b0;
        a1 = (float) (-2.0 * c / a0); a2 = (float) ((1.0 - al) / a0);
    }
    float b0 = 1.f, b1 = 0.f, b2 = 0.f, a1 = 0.f, a2 = 0.f, z1 = 0.f, z2 = 0.f;
};


// One filter + colour chain: low cut, high cut, then the style's saturation and tone filters.
struct Chain
{
    Biquad hp, lp, c1, c2;
    void reset() { hp.reset(); lp.reset(); c1.reset(); c2.reset(); }
    void set (double sr, const Params& p, float delaySec)
    {
        hp.highpass (sr, std::max (20.f, p.lowcut));
        lp.lowpass (sr, std::min (20000.f, std::max (500.f, p.highcut)));
        float f1 = 20000.f, f2 = 20000.f;
        switch (p.style)
        {
            case Tape:   f1 = 12000.f - p.age * 7000.f; f2 = 16000.f; break;
            case BBD:    f1 = std::max (1800.f, 5200.f / (1.f + 3.f * delaySec)) * (1.f - 0.35f * p.age); f2 = f1 * 1.15f; break;
            case Analog: f1 = 7500.f - p.age * 2500.f; f2 = 18000.f; break;
            default: break;
        }
        c1.lowpass (sr, f1); c2.lowpass (sr, f2);
    }
    // noise: a white-noise sample in -1..1
    float run (float y, const Params& p, float noise)
    {
        y = hp.process (y);
        y = lp.process (y);
        const float nGate = std::min (1.f, std::fabs (y) * 40.f);
        switch (p.style)
        {
            case Tape:   y = sat (y, 1.f + 3.5f * p.drive); y = c1.process (y); y += noise * 0.0012f * p.age * nGate; break;
            case BBD:    y = sat (y, 1.f + 2.5f * p.drive); y = c1.process (y); y = c2.process (y); y += noise * 0.0025f * p.age * nGate; break;
            case Analog: y = sat (y, 1.f + 3.f * p.drive); y = c1.process (y); break;
            default: break;
        }
        return y;
    }
};

class DelayLine
{
public:
    void prepare (int minSize)
    {
        int n = 16;
        while (n < minSize) n <<= 1;
        buf.assign ((size_t) n, 0.f);
        mask = n - 1; w = 0; total = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.f); w = 0; total = 0; }
    void push (float x) { buf[(size_t) w] = x; w = (w + 1) & mask; ++total; }
    int size() const { return (int) buf.size(); }
    // d = delay in samples; 1 is the most recently pushed sample.
    float read (float d) const
    {
        d = std::min (std::max (d, 3.f), (float) (mask - 4));
        const float p = (float) w - d;
        const float fl = std::floor (p), t = p - fl;
        const int i = ((int) fl) & mask;
        const float xm1 = buf[(size_t) ((i - 1) & mask)], x0 = buf[(size_t) i], x1 = buf[(size_t) ((i + 1) & mask)], x2 = buf[(size_t) ((i + 2) & mask)];
        const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }
    float readAbs (int64_t a) const { return buf[(size_t) (a & mask)]; }
    int64_t totalPushed() const { return total; }
private:
    std::vector<float> buf;
    int mask = 15, w = 0;
    int64_t total = 0;
};

// Two-head delay-line pitch shifter. ratio is the playback rate: 2 = octave up, -1 = reverse.
class GrainShifter
{
public:
    void prepare (double sr) { dl.prepare ((int) (0.6 * sr)); win = (float) (0.075 * sr); ph = 0.f; }
    void reset() { dl.clear(); ph = 0.f; }
    float process (float x, float ratio)
    {
        dl.push (x);
        const float k = 1.f - ratio, ak = std::fabs (k);
        ph += 1.f; if (ph >= win) ph -= win;
        float p2 = ph + 0.5f * win; if (p2 >= win) p2 -= win;
        auto head = [&] (float p)
        {
            const float d = 4.f + (k >= 0.f ? ak * p : ak * (win - p));
            const float s = std::sin (kPi * p / win);
            return s * s * dl.read (d);
        };
        return head (ph) + head (p2);
    }
private:
    DelayLine dl;
    float win = 3600.f, ph = 0.f;
};

// Frequency shifter (Bode): Hilbert transformer from two all-pass chains, then a quadrature rotation.
class FreqShifter
{
public:
    void reset() { for (auto& c : st) for (auto& z : c) z = {}; prevB = 0.f; ph = 0.0; }
    // shift in Hz, positive moves every partial up.
    float process (float x, float hz, double sr)
    {
        static const float ca[4] = { 0.6923878f, 0.9360654322959f, 0.9882295226860f, 0.9987488452737f };
        static const float cb[4] = { 0.4021921162426f, 0.8561710882420f, 0.9722909545651f, 0.9952884791278f };
        float a = x, b = x;
        for (int i = 0; i < 4; ++i) { a = ap (st[0][(size_t) i], ca[i], a); b = ap (st[1][(size_t) i], cb[i], b); }
        const float bd = prevB; prevB = b;          // second path is delayed by one sample
        ph += 2.0 * 3.14159265358979 * (double) hz / sr;
        if (ph > 3.14159265358979) ph -= 2.0 * 3.14159265358979;
        if (ph < -3.14159265358979) ph += 2.0 * 3.14159265358979;
        return a * (float) std::cos (ph) + bd * (float) std::sin (ph);
    }
private:
    struct Z { float x1 = 0.f, x2 = 0.f, y1 = 0.f, y2 = 0.f; };
    static float ap (Z& z, float c, float x)
    {
        const float c2 = c * c, y = c2 * (x + z.y2) - z.x2;
        z.x2 = z.x1; z.x1 = x; z.y2 = z.y1; z.y1 = y;
        return y;
    }
    std::array<std::array<Z, 4>, 2> st {};
    float prevB = 0.f; double ph = 0.0;
};

// Zavalishin state-variable low-pass for the dub loop. res 0..1.
class DubFilter
{
public:
    void reset() { s1 = s2 = 0.f; }
    float process (float x, float fc, float res, double sr)
    {
        fc = std::min (std::max (fc, 40.f), (float) sr * 0.45f);
        const float g = std::tan (kPi * fc / (float) sr), k = 2.f - 1.6f * std::min (1.f, std::max (0.f, res));
        const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = x - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2.f * v1 - s1; s2 = 2.f * v2 - s2;
        return v2;
    }
private:
    float s1 = 0.f, s2 = 0.f;
};

// Small spring/plate-style diffuser for the space-echo mode: 4 combs and 2 all-passes.
class SmallVerb
{
public:
    void prepare (double sr, int seed)
    {
        static const int combLen[4] = { 1116, 1277, 1422, 1557 }, apLen[2] = { 556, 441 };
        const double k = sr / 44100.0;
        for (int i = 0; i < 4; ++i) { comb[i].assign ((size_t) ((combLen[i] + seed * 23) * k) + 1, 0.f); ci[i] = 0; cz[i] = 0.f; }
        for (int i = 0; i < 2; ++i) { ap[i].assign ((size_t) (apLen[i] * k) + 1, 0.f); ai[i] = 0; }
    }
    void reset() { for (auto& c : comb) std::fill (c.begin(), c.end(), 0.f); for (auto& a : ap) std::fill (a.begin(), a.end(), 0.f); for (auto& z : cz) z = 0.f; }
    float process (float x)
    {
        float y = 0.f;
        for (int i = 0; i < 4; ++i)
        {
            auto& b = comb[i]; float& o = b[(size_t) ci[i]];
            cz[i] += 0.35f * (o - cz[i]);            // damping
            o = x * 0.15f + cz[i] * 0.82f;
            y += o;
            if (++ci[i] >= (int) b.size()) ci[i] = 0;
        }
        for (int i = 0; i < 2; ++i)
        {
            auto& b = ap[i]; float& o = b[(size_t) ai[i]];
            const float d = o; o = y + d * 0.5f; y = d - y * 0.5f;
            if (++ai[i] >= (int) b.size()) ai[i] = 0;
        }
        return y * 0.5f;
    }
private:
    std::array<std::vector<float>, 4> comb; std::array<std::vector<float>, 2> ap;
    int ci[4] = {}, ai[2] = {}; float cz[4] = {};
};

class Engine
{
public:
    static constexpr float kMaxDelaySec = 4.0f;

    void prepare (double rate)
    {
        sr = rate;
        for (auto& l : line) l.prepare ((int) (4.6 * rate) + 16);
        for (auto& s : shifter) s.prepare (rate);
        for (int c = 0; c < 2; ++c) verb[c].prepare (rate, c);
        reset();
    }
    void reset()
    {
        for (auto& l : line) l.clear();
        for (auto& s : shifter) s.reset();
        for (int c = 0; c < 2; ++c)
        {
            loopC[c].reset(); wetC[c].reset(); fshift[c].reset(); dub[c].reset(); verb[c].reset();
            stut[c] = Stutter();
        }
        env = 0.f; wowPhase = flutPhase = lfoPhase = 0.0; noiseLp = 0.f;
        gateEnv = 1.f; gatePos = 0.0; periodCount = 0; randOffset = 0.f;
        initSmoothers = true;
        coefKey = -1.f;
        throwTimer = 0; prevThrowHeld = false; throwSm = 0.f; shiftAmt = 0.f; dubFreqSm = 1200.f;
    }

    // In-place. r may be null for mono.
    void process (float* l, float* r, int n, const Params& p)
    {
        const bool stereo = r != nullptr;
        const float maxD = kMaxDelaySec * (float) sr;
        double baseD = p.sync ? (double) p.beats * 60.0 / std::max (20.0, p.bpm) * sr : (double) p.timeMs * 0.001 * sr;
        baseD = std::min ((double) maxD, std::max (0.002 * sr, baseD));

        if (initSmoothers)
        {
            dSm = (float) baseD; fbSm = p.freeze ? 1.f : p.feedback; mixSm = p.mix; outSm = dbToGain (p.outDb);
            sendSm = (p.freeze || p.throwOnly) ? 0.f : 1.f; dubFreqSm = p.dubFreq;
            initSmoothers = false;
        }
        updateFilters (p, (float) (baseD / sr));

        const float tauD = p.style == Tape ? 0.14f : p.style == Analog ? 0.09f : p.style == BBD ? 0.07f : 0.04f;
        const float aD = coef (tauD), aFb = coef (0.02f), aMix = coef (0.02f), aOut = coef (0.02f), aPitch = coef (0.03f);
        const float duckAtk = coef (0.004f), duckRel = coef (std::max (0.02f, p.duckRelMs * 0.001f));
        const float gAtk = coef (std::max (0.0005f, p.gateAtkMs * 0.001f)), gRel = coef (std::max (0.0005f, p.gateRelMs * 0.001f));
        const float stepsPerSample = (float) (p.bpm / 60.0 / sr / std::max (0.03125f, p.gateBeats));
        if (p.hostPlaying && p.ppq >= 0.0) gatePos = p.ppq / std::max (0.03125f, p.gateBeats);
        const int gateLen = std::min (16, std::max (1, p.gateLen));

        const bool pitchOn = std::fabs (p.pitch) > 0.01f || p.reverse || p.random > 0.01f;
        const float pitchTarget = pitchOn ? 1.f : 0.f;
        const float baseRatio = std::pow (2.f, p.pitch / 12.f) * (p.reverse ? -1.f : 1.f);
        const float fbTarget = p.freeze ? 1.f : std::min (1.1f, std::max (0.f, p.feedback));
        const float mixT = std::min (1.f, std::max (0.f, p.mix)), outT = dbToGain (p.outDb);
        const bool multiTap = p.mode == MultiTap, spaceMode = p.mode == SpaceEcho, dubMode = p.mode == Dub;
        const bool rhythm = p.mode == Rhythm || multiTap || spaceMode;   // all use the tap table below
        std::array<RhythmTap, kMaxTaps> tapTab {};
        int nTaps = 0;
        if (p.mode == Rhythm)
        {
            const RhythmPattern& rp = rhythmPatterns()[(size_t) std::min (7, std::max (0, p.pattern))];
            nTaps = rp.taps;
            for (int i = 0; i < nTaps; ++i) tapTab[(size_t) i] = rp.t[(size_t) i];
        }
        else if (multiTap)
        {
            nTaps = std::min (kMaxTaps, std::max (2, p.taps));
            const float expo = 1.f + 0.35f * std::min (1.f, std::max (0.f, p.tapSpread));
            const float tilt = std::min (1.f, std::max (-1.f, p.tapTilt));
            for (int k = 1; k <= nTaps; ++k)
                tapTab[(size_t) (k - 1)] = { std::pow ((float) k, expo), std::exp (-0.45f * tilt * (float) (k - 1)), (k % 2 ? -0.7f : 0.7f) * (0.4f + 0.6f * (float) k / (float) nTaps) };
        }
        else if (spaceMode)
        {
            static const RhythmTap heads[3] = { { 1.f, 1.f, -0.35f }, { 2.f, 0.9f, 0.f }, { 3.f, 0.8f, 0.35f } };
            const int mask = (p.heads & 7) == 0 ? 1 : (p.heads & 7);
            for (int h = 0; h < 3; ++h) if (mask & (1 << h)) tapTab[(size_t) nTaps++] = heads[h];
        }
        float rhythmGainSum = 0.f;
        for (int i = 0; i < nTaps; ++i) rhythmGainSum += tapTab[(size_t) i].gain;
        const float rhythmOutScale = rhythm ? 1.f / std::sqrt (std::max (1.f, rhythmGainSum * 0.5f)) : 1.f;
        const float shiftTarget = std::fabs (p.shiftHz) > 0.05f ? 1.f : 0.f;
        const float aShift = coef (0.03f), aDub = coef (0.03f), aThrow = coef (0.006f);
        const float throwGain = dbToGain (std::min (12.f, std::max (0.f, p.throwDb)));
        if (p.throwHeld && ! prevThrowHeld) throwTimer = (int) (std::max (20.f, p.throwMs) * 0.001f * (float) sr);
        prevThrowHeld = p.throwHeld;
        const float verbAmt = spaceMode ? std::min (1.f, std::max (0.f, p.spaceVerb)) : 0.f;
        const float modMs = 0.001f * (float) sr;
        float ratioT = std::pow (2.f, randOffset / 12.f) * baseRatio;   // only changes when randOffset rolls
        const int period = std::max ((int) (0.05 * sr), (int) std::min (baseD, 2.0 * sr));

        for (int i = 0; i < n; ++i)
        {
            const float inL = l[i], inR = stereo ? r[i] : l[i];
            dSm += aD * ((float) baseD - dSm);
            fbSm += aFb * (fbTarget - fbSm);
            mixSm += aMix * (mixT - mixSm);
            outSm += aOut * (outT - outSm);
            pitchAmt += aPitch * (pitchTarget - pitchAmt);
            // --- throw envelope
            const bool throwing = p.throwHeld || throwTimer > 0;
            if (throwTimer > 0) --throwTimer;
            throwSm += aThrow * ((throwing ? 1.f : 0.f) - throwSm);
            shiftAmt += aShift * (shiftTarget - shiftAmt);
            dubFreqSm += aDub * (std::min (8000.f, std::max (80.f, p.dubFreq)) - dubFreqSm);
            const float sendT = p.freeze ? 0.f : (p.throwOnly ? throwSm * throwGain : 1.f + throwSm * (throwGain - 1.f));
            sendSm += aFb * (sendT - sendSm);
            const float fbEff = p.freeze ? fbSm : fbSm + throwSm * std::max (0.f, std::min (1.1f, p.throwFb) - fbSm);

            // --- ducking envelope (from dry input)
            const float e = std::max (std::fabs (inL), std::fabs (inR));
            env = e > env ? env + duckAtk * (e - env) : e + (env - e) * (1.f - duckRel);
            const float duckGain = 1.f - p.duck * std::min (1.f, env * 6.f) * (1.f - throwSm);

            // --- gate
            float gOpen = 1.f;
            if (p.gateOn)
            {
                const int step = (int) ((int64_t) std::floor (gatePos) % gateLen + gateLen) % gateLen;
                lastGateStep = step;
                const bool open = ((p.gateBits >> step) & 1u) != 0;
                const float tgt = open ? 1.f : 1.f - std::min (1.f, std::max (0.f, p.gateDepth));
                gateEnv += (tgt > gateEnv ? gAtk : gRel) * (tgt - gateEnv);
                gOpen = gateEnv;
            }
            else gateEnv = 1.f;
            gatePos += stepsPerSample;
            if (gatePos > 1.0e9) gatePos = std::fmod (gatePos, 4096.0);

            // --- modulation (samples)
            wowPhase += 0.55 / sr; flutPhase += 6.3 / sr; lfoPhase += (double) std::max (0.02f, p.modRate) / sr;
            if (wowPhase >= 1.0) wowPhase -= 1.0;
            if (flutPhase >= 1.0) flutPhase -= 1.0;
            if (lfoPhase >= 1.0) lfoPhase -= 1.0;
            noiseState = noiseState * 1664525u + 1013904223u;
            const float white = (float) (noiseState >> 8) * (1.f / 8388608.f) - 1.f;
            noiseLp += 0.0015f * (white - noiseLp);
            float modS[2];
            // tape wow/flutter are shared by both channels: compute the sines once per sample
            const float tapeWow = p.style == Tape ? p.age * (1.6f * (float) std::sin (2.0 * kPi * wowPhase)
                                                   + 0.18f * (float) std::sin (2.0 * kPi * flutPhase) + 6.f * noiseLp) : 0.f;
            for (int c = 0; c < 2; ++c)
            {
                const double ph = lfoPhase + (c == 1 ? 0.25 * p.width : 0.0);
                const float sine = (float) std::sin (2.0 * kPi * ph);
                const float tri = (float) (4.0 * std::fabs (ph - std::floor (ph + 0.5)) - 1.0);
                float ms = 0.f;
                switch (p.style)
                {
                    case Tape:   ms = p.modDepth * 2.f * sine + tapeWow; break;
                    case BBD:    ms = p.modDepth * 4.f * tri; break;
                    case Analog: ms = p.modDepth * 3.f * sine; break;
                    default:     ms = p.modDepth * 2.f * sine; break;
                }
                if (spaceMode) ms += (0.8f * (float) std::sin (2.0 * kPi * wowPhase) + 0.12f * (float) std::sin (2.0 * kPi * flutPhase)) * (0.4f + p.age);
                modS[c] = ms * modMs;
            }

            // --- random pitch jumps / glitch rolls once per period
            if (++periodCount >= period)
            {
                periodCount = 0;
                randOffset = p.random > 0.01f ? std::round ((rnd01() * 2.f - 1.f) * p.random * 12.f) : 0.f;
                for (int c = 0; c < 2; ++c)
                    if (! stut[c].on && p.glitch > 0.01f && rnd01() < p.glitch * 0.8f) startStutter (c, dSm);
                if (stut[0].on) stut[1] = stut[0];
                ratioT = std::pow (2.f, randOffset / 12.f) * baseRatio;
            }
            ratioSm += aPitch * (ratioT - ratioSm);

            // --- per channel
            float wet[2] = { 0.f, 0.f }, fbSig[2] = { 0.f, 0.f };
            const int nch = 2;
            for (int c = 0; c < nch; ++c)
            {
                const float tDelay = (p.mode == Dual && c == 1) ? dSm * std::min (4.f, std::max (0.25f, p.ratio)) : dSm;
                const float mod = modS[c];
                float acc = 0.f, accFb = 0.f, lastTap = 0.f;
                if (rhythm)
                {
                    float wsum = 0.f;
                    for (int t = 0; t < nTaps; ++t)
                    {
                        const auto& tp = tapTab[(size_t) t];
                        const float d = std::min (maxD, dSm * tp.mult) + mod;
                        const float x = readLine (c, d);
                        const float pan = tp.pan * p.width;
                        const float g = c == 0 ? (pan > 0.f ? 1.f - pan : 1.f) : (pan < 0.f ? 1.f + pan : 1.f);
                        acc += x * tp.gain * g;
                        accFb += x * tp.gain;
                        wsum += tp.gain;
                        if (multiTap && t == nTaps - 1) lastTap = x;     // multi-tap feeds back from its last tap
                    }
                    accFb = multiTap ? lastTap : accFb / std::max (0.001f, wsum);
                    acc *= rhythmOutScale;
                }
                else
                {
                    acc = accFb = readLine (c, tDelay + mod);
                }
                // loop processing: filters, colour, then the pitch stage
                const float nz = noiseWhite();
                float y = loopC[c].run (accFb, p, nz);
                // Freeze holds the echoes: crossfade the loop filters/colour out (they would otherwise
                // thin and darken the frozen loop on every pass until it disappears).
                y += (1.f - sendSm) * (accFb - y);
                const float shifted = shifter[c].process (y, ratioSm);
                y += pitchAmt * (shifted - y);
                if (shiftAmt > 0.0005f) y += shiftAmt * (fshift[c].process (y, p.shiftHz, sr) - y);
                if (dubMode) y = dub[c].process (sat (y, 1.6f), dubFreqSm, p.dubRes, sr);
                // wet tap: same chain in rhythm mode (own filter state), else the loop signal
                float w = rhythm ? wetC[c].run (acc, p, nz) : y;
                if (verbAmt > 0.f) w += verbAmt * 0.8f * verb[c].process (w);
                wet[c] = w;
                fbSig[c] = y;
            }

            // --- write to the delay lines
            const float send = sendSm * (p.gateOn && p.gateTarget == 0 ? gOpen : 1.f);
            float wL, wR;
            if (p.mode == PingPong)
            {
                const float mono = 0.5f * (inL + inR);
                wL = mono * send + fbEff * softClip (fbSig[1]);
                wR = fbEff * softClip (fbSig[0]);
                // The echoes bounce L->R->L: expose the right line at full level.
            }
            else
            {
                wL = inL * send + fbEff * softClip (fbSig[0]);
                wR = inR * send + fbEff * softClip (fbSig[1]);
            }
            line[0].push (flush (wL));
            line[1].push (flush (wR));

            // --- output
            float oL = wet[0], oR = wet[1];
            if (! stereo) { oL = oR = 0.5f * (oL + oR); }
            const float m = 0.5f * (oL + oR), s = 0.5f * (oL - oR) * std::min (1.5f, std::max (0.f, p.width));
            oL = m + s; oR = m - s;
            float wg = duckGain * (p.gateOn && p.gateTarget == 1 ? gOpen : 1.f) * (1.f + 0.41f * throwSm);
            const float dry = std::cos (mixSm * 0.5f * kPi), wetG = std::sin (mixSm * 0.5f * kPi) * wg;
            l[i] = (inL * dry + oL * wetG) * outSm;
            if (stereo) r[i] = (inR * dry + oR * wetG) * outSm;
        }
    }

    int currentGateStep() const { return lastGateStep; }
    static float dbToGain (float db) { return std::pow (10.f, db * 0.05f); }

private:
    struct Stutter { bool on = false; int64_t start = 0; int len = 1, t = 0, remaining = 0; float amt = 0.f; };

    float coef (float tau) const { return 1.f - std::exp (-1.f / (std::max (1.0e-4f, tau) * (float) sr)); }
    float rnd01()
    {
        rngState ^= rngState << 13; rngState ^= rngState >> 17; rngState ^= rngState << 5;
        return (float) (rngState & 0xFFFFFFu) * (1.f / 16777216.f);
    }
    static float flush (float x) { return std::fabs (x) < 1.0e-20f ? 0.f : x; }

    void startStutter (int c, float delaySamples)
    {
        auto& s = stut[c];
        s.len = std::min ((int) (0.5 * sr), std::max ((int) (0.03 * sr), (int) (delaySamples * 0.25f)));
        const int age = std::min ((int) (1.5 * sr), (int) delaySamples);
        s.start = line[c].totalPushed() - age;
        s.t = 0; s.remaining = s.len * (2 + (int) (rnd01() * 3.f)); s.on = true;
    }
    float readLine (int c, float d)
    {
        float x = line[c].read (d);
        auto& s = stut[c];
        const float rampStep = 1.f / std::max (1.f, 0.006f * (float) sr);
        if (s.on)
        {
            const int tl = s.t % s.len;
            const float edge = std::min (1.f, std::min ((float) tl, (float) (s.len - tl)) / 48.f);
            const float sx = line[c].readAbs (s.start + tl) * edge;
            s.amt = std::min (1.f, s.amt + rampStep);
            x += s.amt * (sx - x);
            ++s.t;
            if (--s.remaining <= 0) s.on = false;
        }
        else if (s.amt > 0.f) s.amt = std::max (0.f, s.amt - rampStep);
        return x;
    }

    void updateFilters (const Params& p, float delaySec)
    {
        const float key = p.lowcut * 3.1f + p.highcut * 0.7f + (float) p.style * 977.f + p.age * 131.f + delaySec * 17.f;
        if (key == coefKey) return;
        coefKey = key;
        for (int c = 0; c < 2; ++c) { loopC[c].set (sr, p, delaySec); wetC[c].set (sr, p, delaySec); }
    }
    float noiseWhite() { return rnd01() * 2.f - 1.f; }

    double sr = 44100.0;
    std::array<DelayLine, 2> line;
    std::array<GrainShifter, 2> shifter;
    std::array<FreqShifter, 2> fshift;
    std::array<DubFilter, 2> dub;
    std::array<SmallVerb, 2> verb;
    int throwTimer = 0; bool prevThrowHeld = false; float throwSm = 0.f, shiftAmt = 0.f, dubFreqSm = 1200.f;
    std::array<Stutter, 2> stut;
    Chain loopC[2], wetC[2];
    float dSm = 0.f, fbSm = 0.f, mixSm = 0.f, outSm = 1.f, pitchAmt = 0.f, ratioSm = 1.f, sendSm = 1.f;
    float env = 0.f, gateEnv = 1.f, noiseLp = 0.f, randOffset = 0.f, coefKey = -1.f;
    double wowPhase = 0.0, flutPhase = 0.0, lfoPhase = 0.0, gatePos = 0.0;
    int periodCount = 0, lastGateStep = 0;
    bool initSmoothers = true;
    uint32_t rngState = 0x1234567u, noiseState = 0x9E3779B9u;
};
} // namespace echo
