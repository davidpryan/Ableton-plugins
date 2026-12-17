#pragma once
// JUCE-free engine for Synth School: an 8-voice subtractive synth (two oscillators + sub + noise ->
// state-variable filter -> amp, two ADSRs, one LFO) built to be read and heard one stage at a time.
// The engine also publishes "taps" (peak level after each stage and a scope ring buffer) for the signal-flow view.
#include "Params.h"
#include <array>
#include <atomic>
#include <cstdint>

namespace ss
{
constexpr int kVoices = 8;
constexpr int kScope = 512;
constexpr float kPi = 3.14159265358979f;

inline float polyBlep (float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}

inline float oscSample (int wave, float ph, float dt, float pw)
{
    switch (wave)
    {
        case 0: return std::sin (2.f * kPi * ph);
        case 1: return 4.f * std::fabs (ph - 0.5f) - 1.f;
        case 2: return 2.f * ph - 1.f - polyBlep (ph, dt);
        default:
        {
            float v = ph < pw ? 1.f : -1.f;
            v += polyBlep (ph, dt);
            float t2 = ph - pw; if (t2 < 0.f) t2 += 1.f;
            v -= polyBlep (t2, dt);
            return v;
        }
    }
}

struct EnvCoef { float attInc = 0.01f, decC = 0.01f, sus = 1.f, relC = 0.01f; };

inline EnvCoef makeEnv (float aMs, float dMs, float s, float rMs, double sr)
{
    EnvCoef c;
    c.attInc = (float) (1.0 / std::max (1.0, aMs * 0.001 * sr));
    c.decC = 1.f - (float) std::exp (-4.6 / std::max (1.0, dMs * 0.001 * sr));
    c.relC = 1.f - (float) std::exp (-4.6 / std::max (1.0, rMs * 0.001 * sr));
    c.sus = s;
    return c;
}

struct Env
{
    enum Stage { Idle, Att, Dec, Sus, Rel } st = Idle;
    float v = 0;
    void gate() { st = Att; }
    void release() { if (st != Idle) st = Rel; }
    void kill() { st = Idle; v = 0; }
    float tick (const EnvCoef& c)
    {
        switch (st)
        {
            case Idle: break;
            case Att: v += c.attInc; if (v >= 1.f) { v = 1.f; st = Dec; } break;
            case Dec: v += (c.sus - v) * c.decC; if (v <= c.sus + 1e-4f) { v = c.sus; st = Sus; } break;
            case Sus: v = c.sus; break;
            case Rel: v -= v * c.relC; if (v < 1e-4f) { v = 0; st = Idle; } break;
        }
        return v;
    }
};

struct Svf
{
    float ic1 = 0, ic2 = 0;
    void reset() { ic1 = ic2 = 0; }
    // type 0 LP, 1 HP, 2 BP (unity-peak). res 0..1.
    float process (float in, int type, float fc, float res, double sr)
    {
        fc = std::min (std::max (fc, 16.f), (float) (sr * 0.45));
        const float g = std::tan (kPi * fc / (float) sr);
        const float k = 2.f * (1.f - res * 0.96f);
        const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
        const float v3 = in - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
        if (type == 0) return v2;
        if (type == 1) return in - k * v1 - v2;
        return k * v1;
    }
};

// Analytic magnitude of the filter at frequency f (for the response curve in the editor).
inline float filterMagnitude (int type, float fc, float res, float f)
{
    const float k = 2.f * (1.f - res * 0.96f), w = f / std::max (fc, 1.f);
    const float re = 1.f - w * w, im = k * w;
    const float den = std::sqrt (re * re + im * im);
    if (type == 0) return 1.f / den;
    if (type == 1) return w * w / den;
    return k * w / den;
}

struct Transport { bool playing = false; double bpm = 120, ppq = 0; };

class Synth
{
public:
    // Meters / scope for the signal-flow view (written by the audio thread, read by the editor).
    std::atomic<float> tapOsc { 0 }, tapFilter { 0 }, tapOut { 0 };
    std::array<std::atomic<float>, kScope> scope {};
    std::atomic<int> scopePos { 0 };
    std::atomic<int> voicesActive { 0 };

    void prepare (double rate)
    {
        sr = rate; reset(); setParams (params);
    }
    void reset()
    {
        for (auto& v : voices) v = Voice();
        heldCount = 0; lfoPh = 0; shVal = 0; noiseState = 0x2545F491u; bend = 0; mod = 0; ageCounter = 0;
       
        tapOsc = tapFilter = tapOut = 0; voicesActive = 0;
    }
    void setParams (const Params& p)
    {
        params = p;
        ampC = makeEnv (p.ampA, p.ampD, p.ampS, p.ampR, sr);
        fltC = makeEnv (p.fltA, p.fltD, p.fltS, p.fltR, sr);
        gain = std::pow (10.f, p.volumeDb / 20.f);
        glideC = p.glideMs < 1.f ? 1.f : 1.f - (float) std::exp (-1.0 / (p.glideMs * 0.001 * sr));
    }
    void pitchBend (float v) { bend = v; }
    void modWheel (float v) { mod = v; }

    void noteOn (int note, float vel)
    {
        if (params.mono) { monoNoteOn (note, vel); return; }
        Voice* v = nullptr;
        for (auto& c : voices) if (c.note == note && c.active) v = &c;   // retrigger the same key
        for (auto& c : voices) if (! v && ! c.active) v = &c;
        if (! v) { // steal: prefer a releasing voice, then the oldest
            uint32_t best = 0xffffffffu;
            for (auto& c : voices)
            {
                const uint32_t key = (c.amp.st == Env::Rel ? 0u : 0x80000000u) + (uint32_t) (c.age & 0x7fffffff);
                if (key < best) { best = key; v = &c; }
            }
        }
        start (*v, note, vel, true);
    }
    void noteOff (int note)
    {
        if (params.mono) { monoNoteOff (note); return; }
        for (auto& c : voices) if (c.active && c.note == note && c.amp.st != Env::Rel) { c.amp.release(); c.flt.release(); }
    }
    void allNotesOff()
    {
        heldCount = 0;
        for (auto& c : voices) { c.amp.release(); c.flt.release(); }
    }

    void process (float* l, float* r, int n)
    {
        const Params& p = params;
        float pkOsc = 0, pkFlt = 0, pkOut = 0;
        const float lfoInc = p.lfoRate / (float) sr;
        const float depth = std::min (1.f, p.lfoDepth + mod * 0.5f);
        for (int i = 0; i < n; ++i)
        {
            // LFO
            lfoPh += lfoInc;
            if (lfoPh >= 1.f) { lfoPh -= 1.f; shVal = nextNoise(); }
            float lfo = 0;
            switch (p.lfoShape)
            {
                case 0: lfo = std::sin (2.f * kPi * lfoPh); break;
                case 1: lfo = 4.f * std::fabs (lfoPh - 0.5f) - 1.f; break;
                case 2: lfo = 2.f * lfoPh - 1.f; break;
                case 3: lfo = lfoPh < 0.5f ? 1.f : -1.f; break;
                default: lfo = shVal; break;
            }
            const float lfoV = lfo * depth;

            float sum = 0;
            int active = 0;
            for (auto& v : voices)
            {
                if (! v.active) continue;
                ++active;
                const float a = v.amp.tick (ampC);
                const float f = v.flt.tick (fltC);
                if (v.amp.st == Env::Idle) { v.active = false; continue; }

                // glide (mono only; poly voices jump)
                v.pitch += (v.target - v.pitch) * (p.mono ? glideC : 1.f);
                float st = v.pitch + bend * 2.f;
                if (p.lfoDest == 0) st += lfoV * 2.f;
                const double f1 = 440.0 * std::pow (2.0, (st + 12.f * (float) p.o1Oct - 69.f) / 12.f);
                const double f2 = 440.0 * std::pow (2.0, (st + 12.f * (float) p.o2Oct + p.o2Detune * 0.01f - 69.f) / 12.f);
                const float dt1 = (float) std::min (0.49, f1 / sr), dt2 = (float) std::min (0.49, f2 / sr);
                float pw = p.o1Pw;
                if (p.lfoDest == 3) pw = std::min (0.95f, std::max (0.05f, pw + lfoV * 0.4f));

                float x = oscSample (p.o1Wave, v.ph1, dt1, pw);
                if (p.mix > 0.001f) x += p.mix * oscSample (p.o2Wave, v.ph2, dt2, 0.5f);
                if (p.sub > 0.001f) x += p.sub * std::sin (2.f * kPi * v.phSub);
                if (p.noise > 0.001f) x += p.noise * nextNoise();
                x *= 0.4f;
                v.ph1 += (float) dt1; if (v.ph1 >= 1.f) v.ph1 -= 1.f;
                v.ph2 += (float) dt2; if (v.ph2 >= 1.f) v.ph2 -= 1.f;
                v.phSub += (float) (dt1 * 0.5); if (v.phSub >= 1.f) v.phSub -= 1.f;
                pkOsc = std::max (pkOsc, std::fabs (x) * v.vel);

                float oct = p.envAmt * f + p.keyTrack * (v.pitch - 60.f) / 12.f;
                if (p.lfoDest == 1) oct += lfoV * 3.f;
                const float fc = p.cutoff * std::exp2 (oct);
                float y = v.svf.process (x, p.fType, fc, p.res, sr);
                if (! std::isfinite (y)) { v.svf.reset(); y = 0; }
                pkFlt = std::max (pkFlt, std::fabs (y) * v.vel);

                float g = a * v.vel;
                if (p.lfoDest == 2) g *= 1.f - depth * 0.5f * (1.f - lfo);
                sum += y * g;
            }
            voicesActive.store (active, std::memory_order_relaxed);
            float out = std::tanh (sum * gain);
            l[i] = out; if (r) r[i] = out;
            pkOut = std::max (pkOut, std::fabs (out));
            if ((scopeCount++ & 3) == 0)
            {
                const int w = scopePos.load (std::memory_order_relaxed);
                scope[(size_t) w].store (out, std::memory_order_relaxed);
                scopePos.store ((w + 1) % kScope, std::memory_order_relaxed);
            }
        }
        auto smooth = [] (std::atomic<float>& t, float pk) { t.store (std::max (pk, t.load() * 0.9f), std::memory_order_relaxed); };
        smooth (tapOsc, pkOsc); smooth (tapFilter, pkFlt); smooth (tapOut, pkOut);
    }

private:
    struct Voice
    {
        bool active = false; int note = -1; float vel = 0;
        float ph1 = 0, ph2 = 0, phSub = 0, pitch = 60.f, target = 60.f;
        uint64_t age = 0;
        Env amp, flt; Svf svf;
    };

    void start (Voice& v, int note, float vel, bool resetEnv)
    {
        const bool wasActive = v.active;
        v.active = true; v.note = note; v.vel = vel; v.target = (float) note; v.age = ++ageCounter;
        if (! params.mono || ! wasActive) v.pitch = (float) note;
        if (resetEnv)
        {
            if (! wasActive) { v.ph1 = v.ph2 = v.phSub = 0; v.svf.reset(); v.amp.v = 0; v.flt.v = 0; }
            v.amp.gate(); v.flt.gate();
        }
    }
    void monoNoteOn (int note, float vel)
    {
        for (int k = 0; k < heldCount; ++k) if (held[(size_t) k] == note) { for (int j = k; j < heldCount - 1; ++j) held[(size_t) j] = held[(size_t) j + 1]; --heldCount; break; }
        if (heldCount < (int) held.size()) held[(size_t) heldCount++] = note;
        Voice& v = voices[0];
        const bool legato = v.active && v.amp.st != Env::Rel && v.amp.st != Env::Idle;
        for (size_t k = 1; k < voices.size(); ++k) { voices[k].amp.release(); voices[k].flt.release(); }
        start (v, note, vel, ! legato);
    }
    void monoNoteOff (int note)
    {
        for (int k = 0; k < heldCount; ++k) if (held[(size_t) k] == note) { for (int j = k; j < heldCount - 1; ++j) held[(size_t) j] = held[(size_t) j + 1]; --heldCount; break; }
        Voice& v = voices[0];
        if (heldCount > 0) { v.note = held[(size_t) heldCount - 1]; v.target = (float) v.note; }
        else { v.amp.release(); v.flt.release(); }
    }
    float nextNoise()
    {
        noiseState ^= noiseState << 13; noiseState ^= noiseState >> 17; noiseState ^= noiseState << 5;
        return (float) (noiseState & 0xffffff) / (float) 0x7fffff - 1.f;
    }

    double sr = 44100;
    Params params;
    EnvCoef ampC, fltC;
    float gain = 0.3f, glideC = 1.f, lfoPh = 0, shVal = 0, bend = 0, mod = 0;
    uint32_t noiseState = 0x2545F491u;
    uint64_t ageCounter = 0; uint32_t scopeCount = 0;
    std::array<Voice, kVoices> voices {};
    std::array<int, 16> held {};
    int heldCount = 0;
};
} // namespace ss
