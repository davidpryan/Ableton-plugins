#pragma once
// JUCE-free DSP engine for Riser and Impact: risers, downlifters, impacts, braams and build-ups.
// Everything is allocation-free after construction; safe to call from the audio thread.
#include <algorithm>
#include <cmath>
#include <cstdint>

namespace ri
{
constexpr float kPi = 3.14159265358979323846f;
constexpr int kMaxVoices = 4;

enum Mode { Riser = 0, Downlifter, Impact, Braam, Build, NumModes };

struct Params
{
    int   mode = Riser;
    float lengthSec = 4.f;      // riser/downlifter/braam length, impact decay, build-up run-in
    float tension = 0.5f;       // pitch travel of the tonal layer (0 = static, 1 = two octaves)
    float curve = 2.f;          // 1 = linear, 4 = late, explosive build
    float tone = 0.5f;          // tonal layer level
    float noise = 0.8f;         // noise layer level
    float cutLo = 200.f, cutHi = 12000.f;  // filter sweep range, Hz
    float reso = 0.3f;          // 0..1
    float width = 0.7f;         // 0..1
    float drive = 0.2f;         // 0..1
    float detune = 0.3f;        // 0..1
    float sub = 0.5f;           // sub level for impacts and braams
    float decay = 2.5f;         // impact tail used by Build, seconds
    float inputAmt = 1.f;       // how much of the host input is swept by the riser envelope
};

inline float midiToHz (int n) { return 440.f * std::exp2 ((float) (n - 69) / 12.f); }
inline float flush (float x) { return std::fabs (x) < 1e-20f ? 0.f : x; }

struct Rng
{
    uint32_t s = 0x9E3779B9u;
    float next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return (float) (int32_t) s * (1.f / 2147483648.f); }
};

inline float polyBlep (float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}

struct Svf   // TPT state-variable filter
{
    float s1 = 0.f, s2 = 0.f;
    void reset() { s1 = s2 = 0.f; }
    static void coeffs (float cutoff, float res, double sr, float& g, float& k, float& a)
    {
        cutoff = std::min (std::max (cutoff, 10.f), (float) sr * 0.45f);
        g = std::tan (kPi * cutoff / (float) sr);
        k = 2.f - 1.9f * std::min (std::max (res, 0.f), 1.f);
        a = 1.f / (1.f + g * (g + k));
    }
    void process (float x, float g, float k, float a, float& lp, float& bp, float& hp)
    {
        hp = (x - (g + k) * s1 - s2) * a;
        const float v1 = g * hp;
        bp = v1 + s1; s1 = flush (bp + v1);
        const float v2 = g * bp;
        lp = v2 + s2; s2 = flush (lp + v2);
    }
};

class Voice
{
public:
    bool active = false, releasing = false;
    int note = 60;
    uint64_t age = 0;

    void start (int n, float v, const Params& p, double sampleRate, uint32_t seed)
    {
        sr = sampleRate; note = n; vel = 0.35f + 0.65f * v;
        mode = p.mode; t = 0;
        len = std::max<int64_t> (1, (int64_t) ((double) std::max (0.1f, p.lengthSec) * sr));
        tail = std::max<int64_t> (1, (int64_t) ((double) std::max (0.1f, p.decay) * sr));
        switch (mode)
        {
            case Riser: case Downlifter: case Braam: total = len; break;
            case Impact: total = len; break;
            default: total = len + tail; break;
        }
        releasing = false; relGain = 1.f; active = true;
        nL.s = seed | 1u; nR.s = (seed * 2654435761u) | 1u; nM.s = (seed ^ 0xA5A5A5A5u) | 1u;
        fL.reset(); fR.reset(); lpL = lpR = 0.f;
        for (int i = 0; i < 7; ++i) ph[i] = (float) ((seed >> (i * 3)) & 255u) / 256.f;
        subPh = 0.f;
    }

    void release()
    {
        if (mode == Riser || mode == Downlifter) releasing = true;
    }

    // 0..1 position of the filter sweep, used to drive the input effect
    float sweep (const Params& p) const
    {
        if (! active) return 0.f;
        if (mode == Impact || mode == Braam) return 0.f;
        if (mode == Build && t >= len) return 0.f;
        const float x = std::min (1.f, (float) t / (float) len);
        return std::pow (mode == Downlifter ? 1.f - x : x, p.curve);
    }
    float progress() const { return active ? std::min (1.f, (float) t / (float) total) : 0.f; }

    void render (float* L, float* R, int n, const Params& p)
    {
        const float srf = (float) sr;
        const float w = p.width;
        const float lg = std::log2 (std::max (20.f, p.cutHi) / std::max (20.f, p.cutLo));
        const float drv = 1.f + p.drive * 5.f, drvComp = 1.f / (1.f + p.drive * 1.2f);
        // saw stack pan gains
        float gl[7], gr[7], off[7];
        const int nsaw = (mode == Braam) ? 7 : 5;
        for (int j = 0; j < nsaw; ++j)
        {
            off[j] = ((float) j - (float) (nsaw - 1) * 0.5f) / ((float) (nsaw - 1) * 0.5f);
            const float pan = off[j] * w;
            gl[j] = std::cos ((pan + 1.f) * kPi * 0.25f); gr[j] = std::sin ((pan + 1.f) * kPi * 0.25f);
        }
        const float rootBase = midiToHz (note);
        float rootSub = rootBase; while (rootSub > 56.f) rootSub *= 0.5f; while (rootSub < 28.f) rootSub *= 2.f;
        float g = 0.f, k = 1.f, a = 1.f;

        for (int i = 0; i < n; ++i)
        {
            if (! active) return;
            if (t >= total) { active = false; return; }
            float sigL = 0.f, sigR = 0.f, amp = 1.f, cut = 1000.f;
            const bool risePhase = (mode == Riser || mode == Downlifter || (mode == Build && t < len));
            if (risePhase)
            {
                const float x = std::min (1.f, (float) t / (float) len);
                const float u = (mode == Downlifter) ? 1.f - x : x;
                const float s = std::pow (u, p.curve);
                amp = 0.12f + 0.88f * s;
                cut = p.cutLo * std::exp2 (lg * s);
                const float f = rootBase * std::exp2 (p.tension * 2.f * s);
                const float nz = nM.next();
                const float nl = nz * (1.f - w) + nL.next() * w, nr = nz * (1.f - w) + nR.next() * w;
                float tl = 0.f, tr = 0.f;
                for (int j = 0; j < 5; ++j)
                {
                    const float dt = std::min (0.45f, f * (1.f + off[j] * p.detune * 0.014f) / srf);
                    ph[j] += dt; if (ph[j] >= 1.f) ph[j] -= 1.f;
                    const float sw = 2.f * ph[j] - 1.f - polyBlep (ph[j], dt);
                    tl += sw * gl[j]; tr += sw * gr[j];
                }
                sigL = p.tone * tl * 0.2f + p.noise * nl * 0.6f;
                sigR = p.tone * tr * 0.2f + p.noise * nr * 0.6f;
                const float fin = std::min (1.f, (float) t / (0.002f * srf));
                float fout = 1.f;
                if (mode == Build) fout = std::min (1.f, (float) (len - t) / (0.003f * srf));
                else fout = std::min (1.f, (float) (total - t) / (0.004f * srf));
                amp *= fin * fout;
            }
            else if (mode == Braam)
            {
                const float tt = (float) t / srf;
                const float L_ = (float) len / srf;
                const float env = (1.f - std::exp (-tt / 0.012f)) * std::exp (-tt * 3.5f / L_);
                amp = env;
                const float f = rootBase * (1.f + 0.06f * std::exp (-tt / 0.08f));
                float tl = 0.f, tr = 0.f;
                for (int j = 0; j < 7; ++j)
                {
                    const float dt = std::min (0.45f, f * (1.f + off[j] * p.detune * 0.02f) / srf);
                    ph[j] += dt; if (ph[j] >= 1.f) ph[j] -= 1.f;
                    const float sw = 2.f * ph[j] - 1.f - polyBlep (ph[j], dt);
                    tl += sw * gl[j]; tr += sw * gr[j];
                }
                subPh += 0.5f * f / srf; if (subPh >= 1.f) subPh -= 1.f;
                const float sb = std::sin (2.f * kPi * subPh) * p.sub;
                const float br = nM.next() * p.noise * 0.12f;
                sigL = (tl * 0.15f) * (0.4f + p.tone) + sb * 0.5f + br;
                sigR = (tr * 0.15f) * (0.4f + p.tone) + sb * 0.5f + br;
                cut = p.cutLo * std::exp2 (lg * std::exp (-tt * 3.5f / L_));
                amp *= std::min (1.f, (float) (total - t) / (0.01f * srf));
            }
            else   // Impact (stand-alone, or the second half of Build)
            {
                const int64_t t0 = (mode == Build) ? len : 0;
                const float tt = (float) (t - t0) / srf;
                const float dec = std::max (0.1f, (mode == Build) ? p.decay : p.lengthSec);
                const float envN = std::exp (-tt * 5.f / dec), envS = std::exp (-tt * 3.5f / dec);
                const float fsub = rootSub + rootSub * (p.tension * 3.f + 1.5f) * std::exp (-tt / 0.05f);
                subPh += fsub / srf; if (subPh >= 1.f) subPh -= 1.f;
                const float sb = std::sin (2.f * kPi * subPh) * envS * p.sub * 1.2f;
                const float click = nM.next() * std::exp (-tt / 0.004f) * 0.8f;
                const float nz = nM.next();
                const float nl = nz * (1.f - w) + nL.next() * w, nr = nz * (1.f - w) + nR.next() * w;
                float th = 0.f;
                const float f2 = rootSub * 2.f * (1.f + std::exp (-tt / 0.03f) * 0.5f);
                for (int j = 0; j < 3; ++j)
                {
                    const float dt = std::min (0.45f, f2 * (1.f + (float) (j - 1) * p.detune * 0.02f) / srf);
                    ph[j] += dt; if (ph[j] >= 1.f) ph[j] -= 1.f;
                    th += 2.f * ph[j] - 1.f - polyBlep (ph[j], dt);
                }
                th *= p.tone * 0.25f * std::exp (-tt * 8.f / dec);
                sigL = sb + click + th + nl * p.noise * envN * 0.9f;
                sigR = sb + click + th + nr * p.noise * envN * 0.9f;
                cut = std::max (120.f, p.cutLo * std::exp2 (lg * std::exp (-tt / 0.15f)));
                const float fin = std::min (1.f, tt / 0.0004f);
                amp = fin * std::min (1.f, (float) (total - t) / (0.01f * srf));
            }
            if ((t & 7) == 0 || i == 0) Svf::coeffs (cut, p.reso, sr, g, k, a);
            float lp, bp, hp;
            fL.process (std::tanh (sigL * drv) * drvComp, g, k, a, lp, bp, hp); const float yl = lp;
            fR.process (std::tanh (sigR * drv) * drvComp, g, k, a, lp, bp, hp); const float yr = lp;
            float gain = amp * vel * 0.5f;
            if (releasing)
            {
                relGain -= 1.f / (0.06f * srf);
                if (relGain <= 0.f) { active = false; return; }
                gain *= relGain;
            }
            L[i] += yl * gain; R[i] += yr * gain;
            ++t;
            if (t >= total) { active = false; return; }
        }
    }

private:
    double sr = 44100.0;
    int mode = Riser;
    int64_t t = 0, len = 1, tail = 1, total = 1;
    float vel = 1.f, relGain = 1.f, lpL = 0.f, lpR = 0.f, subPh = 0.f;
    float ph[7] {};
    Rng nL, nR, nM;
    Svf fL, fR;
};

// Sweeps the host input with a high-pass that follows the riser envelope (FX use).
struct InputFx
{
    Svf fl, fr;
    float act = 0.f;
    void reset() { fl.reset(); fr.reset(); act = 0.f; }
    // r may be nullptr for mono
    void process (float* l, float* r, int n, float sweep, bool active, float amt, double sr)
    {
        const float target = active ? 1.f : 0.f;
        const float coef = 1.f - std::exp (-1.f / (0.02f * (float) sr));
        const float cut = 30.f * std::exp2 (std::min (1.f, std::max (0.f, sweep)) * 8.2f);
        float g, k, a; Svf::coeffs (cut, 0.25f, sr, g, k, a);
        for (int i = 0; i < n; ++i)
        {
            act += (target - act) * coef;
            const float m = act * amt;
            float lp, bp, hp;
            fl.process (l[i], g, k, a, lp, bp, hp); l[i] += m * (hp - l[i]);
            if (r) { fr.process (r[i], g, k, a, lp, bp, hp); r[i] += m * (hp - r[i]); }
        }
        if (act < 1e-6f) act = 0.f;
    }
};

class Engine
{
public:
    void prepare (double sampleRate) { sr = sampleRate; reset(); }
    void reset()
    {
        for (auto& v : voices) v.active = false;
        counter = 0; seed = 12345u; fx.reset();
    }
    void noteOn (int note, float vel, const Params& p)
    {
        Voice* slot = nullptr;
        for (auto& v : voices) if (! v.active) { slot = &v; break; }
        if (slot == nullptr) { slot = &voices[0]; for (auto& v : voices) if (v.age < slot->age) slot = &v; }
        seed = seed * 1664525u + 1013904223u;
        slot->start (note, vel, p, sr, seed);
        slot->age = ++counter;
    }
    void noteOff (int note) { for (auto& v : voices) if (v.active && v.note == note) v.release(); }
    void allNotesOff() { for (auto& v : voices) v.release(); }
    // adds into L/R (caller zeroes)
    void process (float* L, float* R, int n, const Params& p)
    {
        for (auto& v : voices) if (v.active) v.render (L, R, n, p);
    }
    bool isActive() const { for (auto& v : voices) if (v.active) return true; return false; }
    float getSweep (const Params& p) const { float s = 0.f; for (auto& v : voices) s = std::max (s, v.sweep (p)); return s; }
    float getProgress() const { float s = 0.f; for (auto& v : voices) s = std::max (s, v.progress()); return s; }
    bool hasSweepVoice() const { for (auto& v : voices) if (v.active) return true; return false; }
    InputFx fx;
private:
    double sr = 44100.0;
    Voice voices[kMaxVoices];
    uint64_t counter = 0;
    uint32_t seed = 12345u;
};
}
