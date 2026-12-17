// Glass Keys - 6-operator FM engine. Header-only, no JUCE.
#pragma once
#include "Patch.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace gk
{
constexpr float kPi = 3.14159265358979323846f;
constexpr float kTwoPi = 6.28318530717958647692f;
constexpr int kControlRate = 16; // samples between control updates
constexpr int kMaxVoices = 16;

struct SineTable
{
    static constexpr int N = 4096;
    float t[N + 1];
    SineTable() { for (int i = 0; i <= N; ++i) t[i] = std::sin (kTwoPi * (float) i / (float) N); }
    inline float operator() (float p) const // p in [0,1)
    {
        const float x = p * (float) N;
        const int i = (int) x;
        const float f = x - (float) i;
        return t[i] + f * (t[i + 1] - t[i]);
    }
};
inline const SineTable& sineTable() { static const SineTable s; return s; }

// Band-limited saw / square: additive tables, one per octave of allowed harmonics.
struct BlTables
{
    static constexpr int N = 4096, Levels = 10; // level k holds 2^k harmonics (1..512)
    std::vector<float> saw, sq;
    BlTables() : saw ((size_t) Levels * (N + 1)), sq ((size_t) Levels * (N + 1))
    {
        for (int k = 0; k < Levels; ++k)
        {
            const int H = 1 << k;
            std::vector<double> a (N), b (N);
            for (int i = 0; i < N; ++i)
            {
                double x = 0, y = 0; const double ph = 6.283185307179586 * i / N;
                for (int h = 1; h <= H; ++h)
                {
                    x += std::sin (ph * h) / h;
                    if (h & 1) y += std::sin (ph * h) / h;
                }
                a[(size_t) i] = x; b[(size_t) i] = y;
            }
            // normalise to unit peak (Gibbs overshoot included), keep the 0.8 square level used before
            double pa = 0, pb = 0; for (int i = 0; i < N; ++i) { pa = std::max (pa, std::fabs (a[(size_t) i])); pb = std::max (pb, std::fabs (b[(size_t) i])); }
            for (int i = 0; i <= N; ++i)
            {
                saw[(size_t) (k * (N + 1) + i)] = (float) (-a[(size_t) (i % N)] / pa);   // rising ramp, like 2p-1 shifted by half a cycle
                sq[(size_t) (k * (N + 1) + i)] = (float) (0.8 * b[(size_t) (i % N)] / pb);
            }
        }
    }
    inline float lookup (const std::vector<float>& t, float inc, float p) const
    {
        const float maxH = 0.45f / std::max (inc, 1e-5f);
        int k = maxH < 2.f ? 0 : std::min (Levels - 1, (int) std::floor (std::log2 (maxH)));
        const float x = p * (float) N; const int i = (int) x; const float f = x - (float) i;
        const float* tt = t.data() + (size_t) k * (N + 1);
        return tt[i] + f * (tt[i + 1] - tt[i]);
    }
};
inline const BlTables& blTables() { static const BlTables t; return t; }

inline float oscWave (int w, float p, float inc = 0.f)
{
    const auto& S = sineTable();
    switch (w)
    {
        case 0: return S (p);
        case 1: { const float s = S (p); return ((s > 0.f ? s : 0.f) - 0.3183f) * 1.5f; }
        case 2: return (std::fabs (S (p)) - 0.6366f) * 1.6f;
        case 3: { float q = p * 2.f; q -= std::floor (q); return ((q < 0.5f ? S (q) : 0.f) - 0.3183f) * 1.5f; }
        case 4: return p < 0.5f ? S (p * 2.f) : 0.f;
        case 5: return p < 0.25f ? 4.f * p : (p < 0.75f ? 2.f - 4.f * p : 4.f * p - 4.f);
        case 6: return blTables().lookup (blTables().saw, inc, p);
        default: return blTables().lookup (blTables().sq, inc, p);
    }
}

struct Env
{
    enum Stage { Idle, Attack, Decay, Sustain, Release };
    Stage st = Idle;
    float v = 0.f;

    inline void gateOn() { st = Attack; }
    inline void gateOff() { if (st != Idle) st = Release; }
    inline float tick (float attInc, float decC, float sus, float relC)
    {
        switch (st)
        {
            case Attack:  v += attInc; if (v >= 1.f) { v = 1.f; st = Decay; } break;
            case Decay:
                v = sus + (v - sus) * decC;
                if (v - sus < 0.001f) { v = sus; st = (sus < 0.0005f) ? Idle : Sustain; if (st == Idle) v = 0.f; }
                break;
            case Sustain: v = sus; if (sus < 0.0005f) { st = Idle; v = 0.f; } break;
            case Release: v *= relC; if (v < 0.0002f) { v = 0.f; st = Idle; } break;
            default: break;
        }
        return v;
    }
};

struct Svf
{
    float ic1 = 0, ic2 = 0, ic1b = 0, ic2b = 0;
    float a1 = 0, a2 = 0, a3 = 0, k = 1;
    void set (float fc, float res, double sr)
    {
        fc = std::max (20.f, std::min (fc, (float) sr * 0.45f));
        const float g = std::tan (kPi * fc / (float) sr);
        k = 2.f * (1.f - 0.975f * res);
        a1 = 1.f / (1.f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    inline float stage (float x, float& c1, float& c2, int mode) const
    {
        const float v3 = x - c2, v1 = a1 * c1 + a2 * v3, v2 = c2 + a2 * c1 + a3 * v3;
        c1 = 2.f * v1 - c1; c2 = 2.f * v2 - c2;
        if (mode == 1) return v2;               // low
        if (mode == 2) return x - k * v1 - v2;  // high
        return v1 * k;                          // band (unity peak)
    }
    inline float process (float x, int type)
    {
        switch (type)
        {
            case 1: return stage (x, ic1, ic2, 1);
            case 2: return stage (stage (x, ic1, ic2, 1), ic1b, ic2b, 1);
            case 3: return stage (x, ic1, ic2, 2);
            case 4: return stage (x, ic1, ic2, 3);
            default: return x;
        }
    }
    void reset() { ic1 = ic2 = ic1b = ic2b = 0; }
};

struct Ctx // per-render-call state shared with voices
{
    const Patch* p = nullptr;
    double sr = 44100;
    float bend = 0.f;     // semitones
    float modWheel = 0.f; // 0..1
};

struct Voice
{
    bool active = false, gate = false, held = false;
    int note = 60;
    float vel = 0.8f;
    uint32_t age = 0;
    float pitch = 60.f, targetPitch = 60.f;
    float phase[kNumOps] = {}, y[kNumOps] = {}, fbPrev = 0.f;
    Env env[kNumOps], fenv;
    Svf filt;
    float lfoPhase = 0.f, lfoHold = 0.f, lfoT = 0.f;
    float clickEnv = 0.f;
    uint32_t rng = 12345u;
    float gl = 0.7071f, gr = 0.7071f;

    struct OpCtl { float inc = 0, amp = 0, attInc = 0.01f, decC = 0.99f, sus = 0, relC = 0.99f, am = 0; int wave = 0; } c[kNumOps];
    float fAttInc = 0.01f, fDecC = 0.99f, fSus = 0, fRelC = 0.99f;
    float modScale = 1.f, fltBase = 20000.f, fltEnvAmt = 0.f, fltLfo = 0.f, ampLfo = 0.f, fbAmt = 0.f, clickAmt = 0.f;
    int fltType = 0, carrierMask = 1, nCarriers = 1, usedMask = 1, fbOp = 3;
    const AlgoDef* alg = &algos()[0];
    float lfoNow = 0.f, pitchEnv = 0.f;

    inline float noise() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return (float) (int32_t) rng * (1.f / 2147483648.f); }

    void start (int n, float v, bool fresh, const Patch& pa, double sr, uint32_t a)
    {
        note = n; vel = v; age = a; gate = true; held = false; active = true;
        targetPitch = (float) n;
        if (fresh)
        {
            pitch = targetPitch;
            for (int i = 0; i < kNumOps; ++i) { phase[i] = 0.f; y[i] = 0.f; env[i].v = 0.f; }
            fenv.v = 0.f; fbPrev = 0.f; filt.reset();
        }
        else if (pa.g (Glide) <= 0.f) pitch = targetPitch;
        for (int i = 0; i < kNumOps; ++i) env[i].gateOn();
        fenv.gateOn();
        lfoT = 0.f; lfoPhase = 0.f; lfoHold = noise(); pitchEnv = 1.f;
        clickEnv = v;
        (void) sr;
    }
    void release()
    {
        gate = false; held = false;
        for (int i = 0; i < kNumOps; ++i) env[i].gateOff();
        fenv.gateOff();
    }

    static inline float coefFor (float seconds, double sr) { return std::exp (-6.9f / (std::max (0.0005f, seconds) * (float) sr)); }

    void control (const Ctx& cx)
    {
        const Patch& P = *cx.p;
        const float sr = (float) cx.sr;
        const float dt = (float) kControlRate / sr;

        // glide
        if (P.g (Glide) > 0.0005f) pitch += (targetPitch - pitch) * (1.f - std::exp (-dt / (P.g (Glide) * 0.3f)));
        else pitch = targetPitch;

        // LFO (per voice, restarts on note-on)
        {
            const float rate = P.g (LfoRate);
            lfoPhase += rate * dt; if (lfoPhase >= 1.f) { lfoPhase -= std::floor (lfoPhase); lfoHold = noise(); }
            lfoT += dt;
            const int sh = (int) std::lround (P.g (LfoShape));
            float l = 0.f;
            switch (sh) { case 0: l = sineTable() (lfoPhase); break;
                          case 1: l = oscWave (5, lfoPhase); break;
                          case 2: l = 2.f * lfoPhase - 1.f; break;
                          case 3: l = lfoPhase < 0.5f ? 1.f : -1.f; break;
                          default: l = lfoHold; break; }
            const float fade = P.g (LfoFade) > 0.001f ? std::min (1.f, lfoT / P.g (LfoFade)) : 1.f;
            lfoNow = l * fade;
        }

        pitchEnv *= std::exp (-dt / std::max (0.001f, P.g (PEnvTime) * 0.22f)); // ~-60 dB over PEnvTime
        const float semis = pitch + P.g (Transpose) + cx.bend + pitchEnv * P.g (PEnvAmt) + lfoNow * (P.g (LfoPitch) + cx.modWheel * 0.5f);
        const float freq = 440.f * std::exp2 ((semis - 69.f) / 12.f);

        // macros
        const float bright = std::max (0.f, std::min (1.f, P.g (Bright) + cx.modWheel * 0.3f));
        const float timeScale = std::exp2 ((P.g (Decay) - 0.5f) * 4.f);
        const float glass = P.g (Glass);
        modScale = std::exp2 ((bright - 0.5f) * 3.f) * std::max (0.f, 1.f + lfoNow * P.g (LfoFm));
        fbAmt = P.g (Feedback);

        const int ai = std::max (0, std::min (kNumAlgos - 1, (int) std::lround (P.g (Algo))));
        alg = &algos()[ai];
        carrierMask = alg->carrier;
        usedMask = alg->used; fbOp = alg->fbOp;
        nCarriers = 0; for (int i = 0; i < kNumOps; ++i) if (carrierMask >> i & 1) ++nCarriers;
        unsigned feedsAnother = 0; for (int i = 0; i < kNumOps; ++i) feedsAnother |= alg->mod[i];

        const float glassMult[kNumOps] = { 1.002f, 1.f + 0.07f * glass, 1.f + 0.19f * glass, 1.f + 0.41f * glass, 1.f + 0.29f * glass, 1.f + 0.53f * glass };
        for (int i = 0; i < kNumOps; ++i)
        {
            if (!(usedMask >> i & 1)) { c[i].amp = 0.f; continue; } // not part of this algorithm
            const bool isMod = (feedsAnother >> i & 1) != 0, isCar = (carrierMask >> i & 1) != 0;
            float f;
            if (P.op (i, OFixed) > 0.5f) f = P.op (i, OFixedHz);
            else
            {
                float r = P.ratio (i);
                if (isMod && !isCar) r *= glassMult[i];
                else if (glass > 0.f) r *= 1.f + 0.004f * glass * ((i & 1) ? 1.f : -1.f);
                f = freq * r;
            }
            auto& o = c[i];
            o.inc = f / sr;
            o.wave = (int) std::lround (P.op (i, OWave));
            float level = P.op (i, OLevel);
            level *= 1.f - P.op (i, OVel) * (1.f - vel);
            level *= std::max (0.05f, std::min (4.f, std::exp2 (-P.op (i, OKey) * (float) (note - 60) / 24.f)));
            o.am = P.op (i, OAm);
            o.amp = (o.inc < 0.5f) ? level : 0.f;
            o.attInc = 1.f / std::max (1.f, std::max (0.0006f, P.op (i, OA)) * sr);
            o.decC = coefFor (P.op (i, OD) * timeScale, cx.sr);
            o.sus = P.op (i, OS);
            o.relC = coefFor (P.op (i, OR_) * timeScale, cx.sr);
        }

        fAttInc = 1.f / std::max (1.f, std::max (0.0006f, P.g (FltA)) * sr);
        fDecC = coefFor (P.g (FltD) * timeScale, cx.sr);
        fSus = P.g (FltS);
        fRelC = coefFor (P.g (FltR) * timeScale, cx.sr);
        fltType = (int) std::lround (P.g (FltType));
        float base = P.g (FltCut) * std::exp2 ((bright - 0.5f) * 2.f);
        base *= std::exp2 (P.g (FltKey) * (float) (note - 60) / 12.f);
        base *= std::exp2 ((vel - 0.7f) * 3.f * P.g (FltVel));
        fltBase = base;
        fltEnvAmt = P.g (FltEnv) * 7.f;
        fltLfo = P.g (LfoFilt) * 2.5f;
        ampLfo = P.g (LfoAmp);
        clickAmt = P.g (Click);

        // pan by key position
        const float pan = std::max (-1.f, std::min (1.f, (float) (note - 60) / 36.f)) * P.g (Spread) * 0.35f + 0.5f;
        gl = std::cos (pan * kPi * 0.5f); gr = std::sin (pan * kPi * 0.5f);
    }

    // Renders n samples (mono) and adds panned to L/R. Returns false when the voice has finished.
    bool render (const Ctx& cx, float* L, float* R, int n)
    {
        if (!active) return false;
        const Patch& P = *cx.p;
        constexpr float kIndex = 1.5f; // modulation index in cycles at level 1
        int i0 = 0;
        const float clickCoef = std::exp (-1.f / (0.006f * (float) cx.sr));
        const float carrierGain = 0.7f / std::sqrt ((float) std::max (1, nCarriers));
        (void) P;
        while (i0 < n)
        {
            control (cx);
            const int blk = std::min (kControlRate, n - i0);
            // filter coefficients at control rate
            if (fltType > 0)
            {
                const float oct = fenv.v * fltEnvAmt + lfoNow * fltLfo;
                filt.set (fltBase * std::exp2 (oct), P.g (FltRes), cx.sr);
            }
            for (int s = 0; s < blk; ++s)
            {
                const float fe = fenv.tick (fAttInc, fDecC, fSus, fRelC); (void) fe;
                float out = 0.f;
                for (int i = kNumOps - 1; i >= 0; --i)
                {
                    if (!(usedMask >> i & 1)) continue;
                    auto& o = c[i];
                    float m = 0.f;
                    const unsigned mask = alg->mod[i];
                    for (int j = i + 1; j < kNumOps; ++j) if (mask >> j & 1) m += y[j];
                    float pm = m * kIndex * modScale;
                    if (i == fbOp) pm += fbPrev * fbAmt * 0.5f;
                    float ph = phase[i] + pm;
                    ph -= std::floor (ph);
                    const float e = env[i].tick (o.attInc, o.decC, o.sus, o.relC);
                    float a = o.amp * e;
                    if (o.am > 0.f) a *= 1.f - o.am * 0.5f * (1.f - lfoNow);
                    const float w = oscWave (o.wave, ph, o.inc) * a;
                    // modulators carry their own level; feedback uses a 2-sample average for stability
                    if (i == fbOp) fbPrev = 0.5f * (fbPrev + w);
                    y[i] = w;
                    phase[i] += o.inc; phase[i] -= std::floor (phase[i]);
                    if (carrierMask >> i & 1) out += w;
                }
                out *= carrierGain;
                if (clickAmt > 0.f) { out += noise() * clickEnv * clickAmt * 0.35f; clickEnv *= clickCoef; }
                if (ampLfo > 0.f) out *= 1.f - ampLfo * 0.5f * (1.f - lfoNow);
                out = filt.process (out, fltType);
                L[i0 + s] += out * gl;
                R[i0 + s] += out * gr;
            }
            i0 += blk;
        }
        // finished when every carrier envelope is idle and the click has died
        bool alive = false;
        for (int i = 0; i < kNumOps; ++i) if ((carrierMask >> i & 1) && env[i].st != Env::Idle) alive = true;
        // modulator-only operators that are still sounding don't matter if no carrier is sounding
        if (!alive) { active = false; gate = false; }
        return active;
    }
};

class Engine
{
public:
    Engine() { noteStack.reserve (128); } // mono note stack never allocates on the audio thread
    void prepare (double sampleRate)
    {
        sr = sampleRate;
        allNotesOff (true);
        dcL = dcR = dcX1L = dcX1R = 0.f;
        dcCoef = 1.f - 2.f * kPi * 8.f / (float) sr;
    }

    void noteOn (int note, float velocity, const Patch& pa)
    {
        ++counter;
        mono = pa.g (Mono) > 0.5f;
        if (mono)
        {
            noteStack.erase (std::remove (noteStack.begin(), noteStack.end(), note), noteStack.end());
            noteStack.push_back (note);
            Voice& v = voices[0];
            if (v.active && v.gate) // legato: keep envelopes running, glide to the new pitch
            {
                v.targetPitch = (float) note; v.note = note; v.vel = velocity;
                v.held = false; // a key is down again: the sustain pedal must not release it
            }
            else v.start (note, velocity, !v.active, pa, sr, counter);
            return;
        }
        int idx = -1;
        for (int i = 0; i < kMaxVoices; ++i) if (voices[i].active && voices[i].note == note) { idx = i; break; }
        bool fresh = false;
        if (idx < 0)
        {
            for (int i = 0; i < kMaxVoices; ++i) if (!voices[i].active) { idx = i; fresh = true; break; }
            if (idx < 0)
            {
                uint32_t best = 0xffffffffu; int bi = 0; bool foundRel = false;
                for (int i = 0; i < kMaxVoices; ++i)
                {
                    const bool rel = !voices[i].gate;
                    if (rel && !foundRel) { foundRel = true; best = 0xffffffffu; }
                    if (rel == foundRel && voices[i].age < best) { best = voices[i].age; bi = i; }
                }
                idx = bi;
            }
        }
        voices[idx].start (note, velocity, fresh, pa, sr, counter);
    }

    void noteOff (int note)
    {
        if (mono)
        {
            // voices started before Mono was switched on still need their note-offs
            for (int i = 1; i < kMaxVoices; ++i)
                if (voices[i].active && voices[i].gate && voices[i].note == note)
                {
                    if (sustainDown) voices[i].held = true; else voices[i].release();
                }
            noteStack.erase (std::remove (noteStack.begin(), noteStack.end(), note), noteStack.end());
            Voice& v = voices[0];
            if (!v.active) return;
            if (!noteStack.empty()) { v.targetPitch = (float) noteStack.back(); v.note = noteStack.back(); return; }
            if (sustainDown) v.held = true; else v.release();
            return;
        }
        for (auto& v : voices)
            if (v.active && v.gate && v.note == note)
            {
                if (sustainDown) v.held = true; else v.release();
            }
    }

    void sustain (bool down)
    {
        sustainDown = down;
        if (!down) for (auto& v : voices) if (v.active && v.held) v.release();
    }
    void pitchBend (float v) { bendNorm = v; }
    void modWheel (float v) { mod = v; }
    void allNotesOff (bool hard = false)
    {
        noteStack.clear();
        for (auto& v : voices) { if (hard) { v = Voice(); } else if (v.active) v.release(); }
    }
    int activeVoices() const { int n = 0; for (auto& v : voices) if (v.active) ++n; return n; }

    // Overwrites L/R with n samples.
    void render (const Patch& pa, float* L, float* R, int n)
    {
        std::fill (L, L + n, 0.f); std::fill (R, R + n, 0.f);
        Ctx cx; cx.p = &pa; cx.sr = sr; cx.bend = bendNorm * pa.g (BendRange); cx.modWheel = mod;
        for (auto& v : voices) v.render (cx, L, R, n);
        for (int i = 0; i < n; ++i) // DC blocker
        {
            const float xl = L[i], xr = R[i];
            dcL = xl - dcX1L + dcCoef * dcL; dcX1L = xl; L[i] = dcL;
            dcR = xr - dcX1R + dcCoef * dcR; dcX1R = xr; R[i] = dcR;
        }
    }

private:
    double sr = 44100;
    std::array<Voice, kMaxVoices> voices;
    std::vector<int> noteStack;
    uint32_t counter = 0;
    bool sustainDown = false, mono = false;
    float bendNorm = 0.f, mod = 0.f;
    float dcL = 0, dcR = 0, dcX1L = 0, dcX1R = 0, dcCoef = 0.999f;
};
} // namespace gk
