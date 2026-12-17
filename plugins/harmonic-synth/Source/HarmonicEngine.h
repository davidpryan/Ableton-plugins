#pragma once
// JUCE-free engine for Harmonic Synth: a 16-voice additive synth. Each voice runs 64 sine partials
// as recursive (rotating phasor) oscillators. Every 32 samples it works out each partial's level from
// the drawn spectra A and B (morphed) or a resynthesis table (scanned in time), then shapes it with
// brightness, odd/even balance, the spectral filter, per-partial damping and an anti-alias fade, and
// ramps every partial to its new level across the block, so nothing zips or clicks.
#include "Params.h"
#include "Spectrum.h"
#include <atomic>
#include <cstdint>

namespace hs
{
constexpr int kVoices = 16;
constexpr int kBlock = 32;
constexpr float kLevel = 0.35f;       // per-voice peak-partial normalisation target (RMS = kLevel / sqrt 2)

struct Transport { bool playing = false; double bpm = 120, ppq = 0; };

inline double noteHz (double note) { return 440.0 * std::pow (2.0, (note - 69.0) / 12.0); }

// Partial n (0-based) as a multiple of the fundamental: n+1 for stretch 0, spread up or squeezed down otherwise.
inline float partialRatio (int n, float stretch) { return std::pow ((float) (n + 1), 1.f + 0.25f * stretch); }

class Adsr
{
public:
    enum Stage { Idle, Attack, Decay, Sustain, Release };
    void set (float aMs, float dMs, float s, float rMs, double fs)
    {
        att = (float) (1.0 / std::max (1.0, aMs * 0.001 * fs));
        dec = (float) std::exp (-6.9 / std::max (1.0, dMs * 0.001 * fs));
        rel = (float) std::exp (-6.9 / std::max (1.0, rMs * 0.001 * fs));
        sus = s;
    }
    void gateOn() { stage = Attack; }
    void gateOff() { if (stage != Idle) stage = Release; }
    void reset() { stage = Idle; level = 0; }
    float next()
    {
        switch (stage)
        {
            case Attack:  level += att; if (level >= 1.f) { level = 1.f; stage = Decay; } break;
            case Decay:   level = sus + (level - sus) * dec; if (std::fabs (level - sus) < 1e-5f) { level = sus; stage = Sustain; } break;
            case Sustain: level = sus; break;
            case Release: level *= rel; if (level < 1e-4f) { level = 0; stage = Idle; } break;
            case Idle:    level = 0; break;
        }
        return level;
    }
    bool active() const { return stage != Idle; }
    Stage stage = Idle;
    float level = 0;
private:
    float att = 0.01f, dec = 0.999f, rel = 0.999f, sus = 1.f;
};

struct Voice
{
    bool active = false, held = false, sustained = false;
    int note = -1;
    float vel = 1;
    uint64_t age = 0;
    double pitch = 60, target = 60;      // semitones (glide moves pitch towards target)
    double t = 0;                        // seconds since note-on (drives the resynth scan and damping)
    float frame = 0;                     // resynth table position, for the editor
    Adsr amp, mod;
    alignas (16) float c[kPartials] {}, s[kPartials] {};        // phasor state (cos, sin)
    alignas (16) float lvl[kPartials] {}, damp[kPartials] {}, det[kPartials] {};
};

class Synth
{
public:
    Synth()
    {
        const auto saw = makeShape (ShSaw), sq = makeShape (ShSquare);
        for (int n = 0; n < kPartials; ++n)
        {
            specA[(size_t) n].store (saw[(size_t) n]); specB[(size_t) n].store (sq[(size_t) n]);
            live[(size_t) n].store (0);
        }
        for (auto& v : table) v.store (0);
    }

    // ---- shared data (any thread) ----
    void setSpectrum (int slot, const float* a)
    {
        auto& dst = slot == 0 ? specA : specB;
        for (int n = 0; n < kPartials; ++n) dst[(size_t) n].store (std::isfinite (a[n]) ? std::max (0.f, std::min (1.f, a[n])) : 0.f, std::memory_order_relaxed);
    }
    Spectrum getSpectrum (int slot) const
    {
        Spectrum a {};
        const auto& src = slot == 0 ? specA : specB;
        for (int n = 0; n < kPartials; ++n) a[(size_t) n] = src[(size_t) n].load (std::memory_order_relaxed);
        return a;
    }
    void setTable (const Table& t)
    {
        tableFrames.store (0);
        const int F = std::max (0, std::min (kMaxFrames, t.frames));
        double maxP = 0;
        for (int k = 0; k < F; ++k)
        {
            double pw = 0;
            for (int n = 0; n < kPartials; ++n)
            {
                float v = t.amps[(size_t) (k * kPartials + n)];
                v = std::isfinite (v) ? std::max (0.f, std::min (1.f, v)) : 0.f;
                table[(size_t) (k * kPartials + n)].store (v, std::memory_order_relaxed);
                pw += (double) v * v;
            }
            maxP = std::max (maxP, pw);
        }
        tableNorm.store (maxP > 1e-12 ? (float) (kLevel / std::sqrt (maxP)) : 0.f);
        tableFrameSec.store (std::max (0.002f, t.frameSec));
        tableF0.store (t.f0);
        tableFrames.store (maxP > 1e-12 ? F : 0);
    }
    Table getTable() const
    {
        Table t;
        t.frames = tableFrames.load(); t.frameSec = tableFrameSec.load(); t.f0 = tableF0.load();
        t.amps.assign ((size_t) (t.frames * kPartials), 0.f);
        for (size_t i = 0; i < t.amps.size(); ++i) t.amps[i] = table[i].load (std::memory_order_relaxed);
        return t;
    }

    // ---- audio thread ----
    void prepare (double rate)
    {
        fs = rate;
        reset();
    }

    void reset()
    {
        for (auto& v : voices) { v = Voice(); }
        stackSize = 0; lastPitch = -1; lfoPhase = 0; lfoValue = 0; shValue = 0; vibPhase = 0;
        volSmooth = -1; sustainDown = false;
        outPeak.store (0); activeVoices.store (0);
    }

    void setParams (const Params& np)
    {
        if (np.voiceMode != p.voiceMode && voicesPrepared) allNotesOff (true);
        p = np;
        voicesPrepared = true;
        const float tiltExp = p.tilt / 6.0206f;
        const int count = std::max (1, std::min (kPartials, p.partials));
        for (int n = 0; n < kPartials; ++n)
        {
            float g = n < count ? std::pow ((float) (n + 1), tiltExp) : 0.f;
            if (n > 0)
            {
                const bool odd = (n % 2) == 0;     // partial n+1 is odd
                if (odd && p.oddEven > 0) g *= 1.f - p.oddEven;
                if (! odd && p.oddEven < 0) g *= 1.f + p.oddEven;
            }
            shape[n] = g;
            ratio[n] = partialRatio (n, p.stretch);
            const float pan = n == 0 ? 0.f : std::max (-1.f, std::min (1.f, p.width * std::sin ((float) n * 2.39996f)));
            panL[n] = std::sqrt (1.f - pan); panR[n] = std::sqrt (1.f + pan);
        }
    }

    void beginBlock (const Transport& t) { tr = t; samplesIntoBlock = 0; }

    void noteOn (int note, float vel)
    {
        vel = std::max (0.f, std::min (1.f, vel));
        if (p.voiceMode != Poly) { monoNoteOn (note, vel); return; }
        Voice* v = nullptr;
        for (auto& x : voices) if (x.active && x.note == note) { v = &x; break; }
        if (v == nullptr) for (auto& x : voices) if (! x.active) { v = &x; break; }
        if (v == nullptr)
        {   // steal: the oldest released voice, else the oldest
            for (auto& x : voices) if (! x.held && ! x.sustained && (v == nullptr || x.age < v->age)) v = &x;
            if (v == nullptr) for (auto& x : voices) if (v == nullptr || x.age < v->age) v = &x;
        }
        startVoice (*v, note, vel, true);
    }

    void noteOff (int note)
    {
        if (p.voiceMode != Poly) { monoNoteOff (note); return; }
        for (auto& v : voices)
            if (v.active && v.held && v.note == note)
            {
                v.held = false;
                if (sustainDown) v.sustained = true;
                else { v.amp.gateOff(); v.mod.gateOff(); }
            }
    }

    void sustain (bool down)
    {
        sustainDown = down;
        if (down) return;
        for (auto& v : voices)
            if (v.active && v.sustained && ! v.held) { v.sustained = false; v.amp.gateOff(); v.mod.gateOff(); }
    }

    void allNotesOff (bool hard = false)
    {
        stackSize = 0; sustainDown = false;
        for (auto& v : voices)
        {
            v.held = false; v.sustained = false;
            if (hard) { v.active = false; v.amp.reset(); v.mod.reset(); }
            else { v.amp.gateOff(); v.mod.gateOff(); }
        }
    }

    void pitchBend (float v) { bendValue = std::max (-1.f, std::min (1.f, v)); }
    void modWheel (float v) { wheel = std::max (0.f, std::min (1.f, v)); }

    void process (float* L, float* R, int n)
    {
        for (int i = 0; i < n; ++i) { L[i] = 0; if (R) R[i] = 0; }
        int done = 0;
        int count = 0;
        while (done < n)
        {
            const int len = std::min (kBlock, n - done);
            updateLfo (len);
            for (auto& v : voices) if (v.active) renderVoice (v, L + done, R ? R + done : nullptr, len);
            done += len;
            samplesIntoBlock += len;
        }
        for (auto& v : voices) if (v.active) ++count;
        activeVoices.store (count, std::memory_order_relaxed);

        const float target = std::pow (10.f, p.volumeDb / 20.f);
        if (volSmooth < 0) volSmooth = target;
        const float k = 1.f - std::exp (-1.f / (0.02f * (float) fs));
        float pk = 0;
        for (int i = 0; i < n; ++i)
        {
            volSmooth += (target - volSmooth) * k;
            L[i] *= volSmooth;
            if (R) R[i] *= volSmooth;
            pk = std::max (pk, std::fabs (L[i]));
            if (R) pk = std::max (pk, std::fabs (R[i]));
        }
        outPeak.store (std::max (pk, outPeak.load (std::memory_order_relaxed) * 0.9f), std::memory_order_relaxed);
    }

    const Params& params() const { return p; }
    double sampleRate() const { return fs; }
    float lfoNow() const { return lfoValue; }

    // UI feedback (written on the audio thread)
    std::array<std::atomic<float>, kPartials> live;     // the newest voice's partial levels (0..1 scale)
    std::atomic<float> liveFrame { 0 }, liveMorph { 0 }, liveF0 { 0 }, liveCutoff { 0 }, outPeak { 0 };
    std::atomic<int> activeVoices { 0 };

private:
    void startVoice (Voice& v, int note, float vel, bool retrigger)
    {
        const bool silent = ! v.active || v.amp.level < 1e-3f;
        if (silent)
        {
            for (int n = 0; n < kPartials; ++n)
            {
                // Aligned: every partial starts at a zero crossing. Spread: Schroeder phases, which keep the
                // peak level low for any spectrum. Random: different on every note.
                const float a = p.phase == 2 ? rnd() * 6.2831853f
                              : p.phase == 1 ? 3.14159265f * (float) (n * n) / (float) kPartials : 0.f;
                v.c[n] = std::cos (a); v.s[n] = std::sin (a);
                v.lvl[n] = 0;
            }
            v.amp.reset(); v.mod.reset();
        }
        for (int n = 0; n < kPartials; ++n) { v.damp[n] = 1.f; v.det[n] = n == 0 ? 0.3f * (rnd() * 2.f - 1.f) : rnd() * 2.f - 1.f; }
        v.active = true; v.held = true; v.sustained = false;
        v.note = note; v.vel = vel; v.age = ++ageCounter; v.t = 0;
        v.target = note;
        if (p.glideMs > 0.5f && lastPitch >= 0) v.pitch = silent ? lastPitch : v.pitch;
        else v.pitch = note;
        lastPitch = note;
        if (retrigger) { v.amp.gateOn(); v.mod.gateOn(); }
    }

    void monoNoteOn (int note, float vel)
    {
        // remove if already in the stack, then push
        int w = 0;
        for (int i = 0; i < stackSize; ++i) if (stack[(size_t) i] != note) stack[(size_t) w++] = stack[(size_t) i];
        stackSize = w;
        if (stackSize < (int) stack.size()) stack[(size_t) stackSize++] = note;
        Voice& v = voices[0];
        const bool overlapping = v.active && v.held;
        const bool silent = ! v.active || v.amp.level < 1e-3f;
        if (silent) { startVoice (v, note, vel, true); return; }
        v.note = note; v.target = note; v.held = true; v.sustained = false; v.age = ++ageCounter;
        if (p.glideMs <= 0.5f) v.pitch = note;
        lastPitch = note;
        if (! (p.voiceMode == Legato && overlapping))
        {
            v.vel = vel; v.t = 0;
            for (int n = 0; n < kPartials; ++n) v.damp[n] = 1.f;
            v.amp.gateOn(); v.mod.gateOn();
        }
    }

    void monoNoteOff (int note)
    {
        int w = 0;
        for (int i = 0; i < stackSize; ++i) if (stack[(size_t) i] != note) stack[(size_t) w++] = stack[(size_t) i];
        stackSize = w;
        Voice& v = voices[0];
        if (! v.active || v.note != note) return;
        if (stackSize > 0)
        {
            const int back = stack[(size_t) stackSize - 1];
            v.note = back; v.target = back; lastPitch = back;
            if (p.glideMs <= 0.5f) v.pitch = back;
            if (p.voiceMode == Mono) { v.t = 0; for (int n = 0; n < kPartials; ++n) v.damp[n] = 1.f; v.amp.gateOn(); v.mod.gateOn(); }
            return;
        }
        v.held = false;
        if (sustainDown) v.sustained = true;
        else { v.amp.gateOff(); v.mod.gateOff(); }
    }

    static double syncBeats (int sync)
    {
        static const double b[] = { 0, 16, 8, 4, 2, 1, 0.5, 0.25, 2.0 / 3.0, 1.0 / 3.0, 1.5, 0.75 };
        return sync > 0 && sync < 12 ? b[sync] : 0;
    }

    void updateLfo (int len)
    {
        const double beats = syncBeats (p.lfoSync);
        const double prev = lfoPhase;
        if (beats > 0 && tr.playing)
        {
            const double ppq = tr.ppq + (double) samplesIntoBlock / fs * tr.bpm / 60.0;
            lfoPhase = ppq / beats; lfoPhase -= std::floor (lfoPhase);
        }
        else
        {
            const double hz = beats > 0 ? tr.bpm / 60.0 / beats : (double) p.lfoRate;
            lfoPhase += hz * len / fs; lfoPhase -= std::floor (lfoPhase);
        }
        if (lfoPhase < prev) shValue = rnd() * 2.f - 1.f;
        const float ph = (float) lfoPhase;
        switch (p.lfoShape)
        {
            case 0: lfoValue = std::sin (6.2831853f * ph); break;
            case 1: lfoValue = ph < 0.5f ? 4.f * ph - 1.f : 3.f - 4.f * ph; break;
            case 2: lfoValue = 1.f - 2.f * ph; break;
            case 3: lfoValue = ph < 0.5f ? 1.f : -1.f; break;
            default: lfoValue = shValue; break;
        }
        vibPhase += 5.5 * len / fs; vibPhase -= std::floor (vibPhase);
    }

    void renderVoice (Voice& v, float* L, float* R, int len)
    {
        const double dt = (double) len / fs;
        // envelopes: block-rate mod env, per-sample amp env
        v.amp.set (p.ampA, p.ampD, p.ampS, p.ampR, fs);
        v.mod.set (p.envA, p.envD, p.envS, p.envR, fs);
        const float me = v.mod.level;
        for (int i = 0; i < len; ++i) v.mod.next();

        // pitch
        if (p.glideMs > 0.5f) v.pitch += (v.target - v.pitch) * (1.0 - std::exp (-dt / (p.glideMs * 0.001 / 3.0)));
        else v.pitch = v.target;
        const double vib = p.lfoPitch * 2.0 * lfoValue + wheel * 0.5 * std::sin (6.283185307 * vibPhase);
        const double semis = v.pitch + p.tune + p.fine * 0.01 + bendValue * p.bend + vib;
        const float f0 = (float) noteHz (semis);

        // spectrum
        const float m = std::max (0.f, std::min (1.f, p.morph + p.envMorph * me + p.lfoMorph * lfoValue));
        float raw[kPartials];
        const int F = p.source == 1 ? tableFrames.load (std::memory_order_relaxed) : 0;
        bool resynth = false;
        if (F > 0)
        {
            resynth = true;
            double pos = m * (F - 1) + (p.scan > 0.001f ? v.t * p.scan / tableFrameSec.load (std::memory_order_relaxed) : 0.0);
            int a, b;
            if (p.scanLoop && F > 1) { pos = std::fmod (pos, (double) F); a = (int) pos; b = (a + 1) % F; }
            else { pos = std::min (pos, (double) (F - 1)); a = (int) pos; b = std::min (a + 1, F - 1); }
            const float fr = (float) (pos - a);
            for (int n = 0; n < kPartials; ++n)
                raw[n] = table[(size_t) (a * kPartials + n)].load (std::memory_order_relaxed) * (1.f - fr)
                       + table[(size_t) (b * kPartials + n)].load (std::memory_order_relaxed) * fr;
            v.frame = (float) pos;
        }
        else
            for (int n = 0; n < kPartials; ++n)
                raw[n] = specA[(size_t) n].load (std::memory_order_relaxed) * (1.f - m) + specB[(size_t) n].load (std::memory_order_relaxed) * m;

        double pRaw = 0, pShaped = 0;
        float shaped[kPartials];
        for (int n = 0; n < kPartials; ++n)
        {
            shaped[n] = raw[n] * shape[n];
            pRaw += (double) raw[n] * raw[n];
            pShaped += (double) shaped[n] * shaped[n];
        }
        float g = 0;
        if (pShaped > 1e-14)
            g = resynth ? (float) (tableNorm.load (std::memory_order_relaxed) * std::sqrt (pRaw / pShaped)) : (float) (kLevel / std::sqrt (pShaped));
        g = std::min (g, 60.f) * (1.f - p.velAmp * (1.f - v.vel));

        // filter cutoff
        const float oct = p.filtEnv * 6.f * me + p.lfoCut * 3.f * lfoValue + p.keyTrack * (float) (v.pitch - 60.0) / 12.f + p.filtVel * 3.f * v.vel;
        const float fc = std::max (20.f, std::min (30000.f, p.cutoff * std::exp2 (oct)));

        const float limit = (float) std::min (0.46 * fs, 21000.0);
        const float dampK = p.damping * p.damping * 25.f / 1000.f;
        const float twoPiOverFs = (float) (6.283185307179586 / fs);
        const float detCents = p.detune * 22.f;
        const bool publish = v.age == ageCounter;
        alignas (16) float bl[kBlock] {}, br[kBlock] {};

        for (int n = 0; n < kPartials; ++n)
        {
            const float fn = f0 * ratio[n] * (detCents > 0 ? std::exp2 (v.det[n] * detCents / 1200.f) : 1.f);
            if (dampK > 0) v.damp[n] *= std::exp (-dampK * fn * (float) dt);
            const float fade = std::max (0.f, std::min (1.f, (limit - fn) / (0.08f * limit)));
            const float lv = shaped[n] * filterGain (p.filtType, fc, p.reso, fn) * v.damp[n] * fade;
            if (publish) live[(size_t) n].store (lv, std::memory_order_relaxed);
            const float tgt = lv * g;
            float a = v.lvl[n];
            if (a < 1e-7f && tgt < 1e-7f) { v.lvl[n] = 0; continue; }
            const float w = std::min (fn, 0.5f * (float) fs) * twoPiOverFs;
            const float cr = std::cos (w), ci = std::sin (w);
            float c = v.c[n], s = v.s[n];
            const float norm = 1.5f - 0.5f * (c * c + s * s);
            c *= norm; s *= norm;
            const float da = (tgt - a) / (float) len, pl = panL[n], pr = panR[n];
            for (int i = 0; i < len; ++i)
            {
                const float c2 = c * cr - s * ci;
                s = c * ci + s * cr; c = c2;
                a += da;
                const float o = a * s;
                bl[i] += o * pl; br[i] += o * pr;
            }
            v.c[n] = c; v.s[n] = s; v.lvl[n] = tgt;
        }
        if (publish)
        {
            liveFrame.store (resynth ? v.frame : -1.f, std::memory_order_relaxed);
            liveMorph.store (m, std::memory_order_relaxed);
            liveF0.store (f0, std::memory_order_relaxed);
            liveCutoff.store (fc, std::memory_order_relaxed);
        }

        for (int i = 0; i < len; ++i)
        {
            const float e = v.amp.next();
            if (R) { L[i] += bl[i] * e; R[i] += br[i] * e; }
            else L[i] += 0.5f * (bl[i] + br[i]) * e;
        }
        v.t += dt;
        if (! v.amp.active()) { v.active = false; v.held = false; v.sustained = false; for (auto& x : v.lvl) x = 0; }
    }

    float rnd() { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) / 16777216.f; }

    double fs = 48000;
    Params p;
    bool voicesPrepared = false;
    Transport tr;
    int samplesIntoBlock = 0;
    std::array<Voice, kVoices> voices;
    std::array<int, 16> stack {};
    int stackSize = 0;
    double lastPitch = -1;
    uint64_t ageCounter = 0;
    float shape[kPartials] {}, ratio[kPartials] {}, panL[kPartials] {}, panR[kPartials] {};
    double lfoPhase = 0, vibPhase = 0;
    float lfoValue = 0, shValue = 0, bendValue = 0, wheel = 0, volSmooth = -1;
    bool sustainDown = false;
    uint32_t rng = 0x1234567u;

    std::array<std::atomic<float>, kPartials> specA, specB;
    std::array<std::atomic<float>, kMaxFrames * kPartials> table;
    std::atomic<int> tableFrames { 0 };
    std::atomic<float> tableFrameSec { 0.05f }, tableNorm { 0 }, tableF0 { 0 };
};
} // namespace hs
