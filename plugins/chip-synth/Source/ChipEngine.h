#pragma once
// JUCE-free engine for Chip Synth: up to 8 voices of pulse / triangle / LFSR noise, a pitch slide,
// delayed vibrato, a 4-bit-style envelope option, bit and sample-rate reduction, and an arpeggiator.
#include "Params.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>

namespace cs
{
struct Transport { bool playing = false; double bpm = 120.0, ppq = 0.0; };

constexpr int kMaxVoices = 8;
constexpr int kMaxHeld = 16;

inline float polyBlep (float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}

inline float triangleOf (float ph) { return 1.f - 4.f * std::fabs (ph - 0.5f); }
inline float quantise (float x, float levels) { return std::floor (x * levels + 0.5f) / levels; }

// Authentic duty steps (12.5 / 25 / 50 / 75 %).
inline float snapDuty (float d)
{
    return d < 0.1875f ? 0.125f : d < 0.375f ? 0.25f : d < 0.625f ? 0.5f : 0.75f;
}

// One cycle of the waveform as the UI draws it (noise is shown as a fixed LFSR run).
inline void previewCycle (const Params& p, float* out, int n)
{
    uint16_t l = 1;
    for (int i = 0; i < n; ++i)
    {
        const float ph = (float) i / (float) n;
        float y = 0.f;
        if (p.wave == 0)
        {
            const float d = p.authentic ? snapDuty (p.duty) : p.duty;
            y = ph < d ? 1.f : -1.f;
        }
        else if (p.wave == 1)
        {
            y = triangleOf (ph);
            if (p.authentic) y = quantise (y * 0.5f + 0.5f, 15.f) * 2.f - 1.f;
        }
        else
        {
            const int tap = p.wave == 3 ? 6 : 1;
            const unsigned b = (l ^ (l >> tap)) & 1u;
            l = (uint16_t) ((l >> 1) | (b << 14));
            y = (l & 1u) ? 1.f : -1.f;
        }
        if (p.bits < 15.5f) { const float q = std::exp2 (p.bits - 1.f); y = std::round (y * q) / q; }
        out[i] = y;
    }
}

class Synth
{
public:
    std::atomic<float> outPeak { 0.f };
    std::atomic<int> voicesActive { 0 }, arpStep { -1 };

    void prepare (double rate)
    {
        fs = rate;
        reset();
    }

    void reset()
    {
        for (auto& v : voices) v = Voice();
        nHeld = 0; nStack = 0; nArpOn = 0; arpActive = false; arpPos = 0; arpPhase = 0; gateLeft = -1;
        crushHold = 0; crushAcc = 0; toneState = 0; dcX = dcY = 0; pwmPhase = 0; gainSmooth = std::pow (10.f, p.volumeDb / 20.f);
        bend = 0; mod = 0; outPeak = 0.f; voicesActive = 0; arpStep = -1;
    }

    void setParams (const Params& np)
    {
        if (np.voices != p.voices || (p.arpOn && ! np.arpOn))
        {
            for (auto& v : voices) if (v.stage != 0 && v.stage != 4) release (v);
            nStack = 0;
            if (p.arpOn && ! np.arpOn) { nArpOn = 0; arpActive = false; gateLeft = -1; arpStep = -1; }
        }
        const bool arpWasOn = p.arpOn;
        p = np;
        if (p.arpOn && ! arpWasOn)
        {   // switching the arp on: held keys move into the arp
            for (auto& v : voices) if (v.stage != 0 && v.stage != 4) release (v);
            nStack = 0;
        }
    }

    void beginBlock (const Transport& t) { tr = t; }

    // ---- MIDI ----
    void noteOn (int note, float vel)
    {
        vel = std::clamp (vel, 0.f, 1.f);
        if (p.arpOn)
        {
            removeHeld (note);
            if (nHeld < kMaxHeld) held[(size_t) nHeld++] = { note, vel };
            if (! arpActive) startArp();
            return;
        }
        voiceOn (note, vel);
    }

    void noteOff (int note)
    {
        if (p.arpOn)
        {
            removeHeld (note);
            if (nHeld == 0) stopArp();
            return;
        }
        voiceOff (note);
    }

    void allNotesOff()
    {
        nHeld = 0; nStack = 0;
        stopArp();
        for (auto& v : voices) if (v.stage != 0 && v.stage != 4) release (v);
    }

    void pitchBend (float v) { bend = std::clamp (v, -1.f, 1.f); }
    void modWheel (float v) { mod = std::clamp (v, 0.f, 1.f); }

    // ---- audio ----
    void process (float* l, float* r, int n)
    {
        const int nv = voiceLimit();
        const float attInc = 1.f / std::max (1.f, p.attackMs * 0.001f * (float) fs);
        const float decInc = 1.f / std::max (1.f, p.decayMs * 0.001f * (float) fs);
        const float relInc = 1.f / std::max (1.f, p.releaseMs * 0.001f * (float) fs);
        const float voiceGain = 1.f / std::sqrt ((float) nv);
        const float target = std::pow (10.f, p.volumeDb / 20.f);
        const bool crushBits = p.bits < 15.5f, crushRate = p.crushHz < 47000.f, toneOn = p.toneHz < 19500.f;
        const float bitLevels = std::exp2 (p.bits - 1.f);
        const float crushInc = (float) std::min (1.0, p.crushHz / fs);
        const float toneA = 1.f - std::exp (-6.2831853f * std::min (p.toneHz, 20000.f) / (float) fs);
        const float dcA = 1.f - std::exp (-6.2831853f * 15.f / (float) fs);
        const double stepsPerSec = arpStepsPerSecond();
        const float arpInc = (float) (stepsPerSec / fs);
        const int gateSamples = (int) std::max (1.0, p.arpGate / std::max (0.01, stepsPerSec) * fs);
        float peak = 0.f;

        for (int i = 0; i < n; ++i)
        {
            // arpeggiator clock
            if (arpActive && nHeld > 0)
            {
                arpPhase += arpInc;
                if (arpPhase >= 1.f) { arpPhase -= 1.f; if (arpPhase > 1.f) arpPhase = 0.f; arpTrigger (gateSamples); }
            }
            if (gateLeft >= 0 && --gateLeft < 0) arpRelease();

            pwmPhase += p.pwmRate / (float) fs;
            if (pwmPhase >= 1.f) pwmPhase -= 1.f;
            const float pwm = std::sin (6.2831853f * pwmPhase);

            float mix = 0.f;
            for (int k = 0; k < nv; ++k)
                if (voices[(size_t) k].stage != 0) mix += renderVoice (voices[(size_t) k], pwm, attInc, decInc, relInc);
            mix *= voiceGain;
            // voices above the limit (after a voice-count change) fade out on their own
            for (int k = nv; k < kMaxVoices; ++k) if (voices[(size_t) k].stage != 0) voices[(size_t) k] = Voice();

            dcX += dcA * (mix - dcX); mix -= dcX;   // removes the DC an off-centre pulse carries
            if (crushRate)
            {
                crushAcc += crushInc;
                if (crushAcc >= 1.f) { crushAcc -= 1.f; crushHold = mix; }
                mix = crushHold;
            }
            if (crushBits) mix = std::round (mix * bitLevels) / bitLevels;
            if (toneOn) { toneState += toneA * (mix - toneState); mix = toneState; }

            gainSmooth += 0.002f * (target - gainSmooth);
            float y = mix * gainSmooth;
            if (! std::isfinite (y)) y = 0.f;
            y = std::clamp (y, -2.f, 2.f);
            l[i] = y;
            if (r != nullptr) r[i] = y;
            peak = std::max (peak, std::fabs (y));
        }
        outPeak.store (peak);
        int act = 0;
        for (int k = 0; k < kMaxVoices; ++k) if (voices[(size_t) k].stage != 0) ++act;
        voicesActive.store (act);
    }

private:
    struct Held { int note; float vel; };
    struct Voice
    {
        int stage = 0;            // 0 idle, 1 attack, 2 decay, 3 sustain, 4 release
        int note = 60; float vel = 1.f, level = 0.f, curNote = 60.f;
        bool gate = false, arp = false;
        float ph = 0, subPh = 0, nAcc = 0, nOut = 1.f, vibPhase = 0;
        uint16_t lfsr = 1;
        int64_t age = 0, slideAge = 0, order = 0;
    };

    int voiceLimit() const { return p.voices == 0 ? 1 : p.voices == 1 ? 2 : p.voices == 2 ? 4 : 8; }

    void release (Voice& v) { v.gate = false; v.stage = 4; }

    void trigger (Voice& v, int note, float vel, bool fromArp, bool legato)
    {
        const bool wasIdle = v.stage == 0;
        const bool keep = legato && ! wasIdle && v.stage != 4;
        if (wasIdle) { v.level = 0.f; v.ph = 0.f; v.subPh = 0.f; v.lfsr = 1; v.nAcc = 0.f; v.vibPhase = 0.f; }
        if (! keep) { v.slideAge = 0; v.age = 0; v.stage = 1; }
        const bool glide = p.glideMs > 0.5f && voiceLimit() == 1 && legato && ! wasIdle;
        if (! glide) v.curNote = (float) note;
        v.note = note; v.vel = vel; v.gate = true; v.arp = fromArp; v.order = ++orderCounter;
    }

    void voiceOn (int note, float vel, bool fromArp = false)
    {
        if (voiceLimit() == 1)
        {
            removeStack (note);
            if (nStack < kMaxHeld) stack[(size_t) nStack++] = note;
            auto& v = voices[0];
            const bool legato = v.gate && v.stage != 0;
            trigger (v, note, vel, fromArp, legato);
            return;
        }
        const int nv = voiceLimit();
        for (int k = 0; k < nv; ++k)   // same note again: retrigger that voice
            if (voices[(size_t) k].stage != 0 && voices[(size_t) k].note == note && voices[(size_t) k].gate)
            { trigger (voices[(size_t) k], note, vel, fromArp, false); return; }
        int pick = -1;
        for (int k = 0; k < nv; ++k) if (voices[(size_t) k].stage == 0) { pick = k; break; }
        if (pick < 0)
        {   // steal: prefer releasing voices, then the oldest note
            int64_t best = INT64_MAX;
            for (int k = 0; k < nv; ++k)
            {
                const auto& v = voices[(size_t) k];
                const int64_t score = v.order + (v.stage == 4 ? 0 : (int64_t) 1000000000);
                if (score < best) { best = score; pick = k; }
            }
            voices[(size_t) pick].stage = 0;
        }
        trigger (voices[(size_t) pick], note, vel, fromArp, false);
    }

    void voiceOff (int note, bool fromArp = false)
    {
        (void) fromArp;
        if (voiceLimit() == 1)
        {
            const bool wasTop = nStack > 0 && stack[(size_t) nStack - 1] == note;
            removeStack (note);
            auto& v = voices[0];
            if (nStack == 0) { if (v.stage != 0) release (v); }
            else if (wasTop) trigger (v, stack[(size_t) nStack - 1], v.vel, false, true);
            return;
        }
        for (int k = 0; k < voiceLimit(); ++k)
            if (voices[(size_t) k].stage != 0 && voices[(size_t) k].note == note && voices[(size_t) k].gate) release (voices[(size_t) k]);
    }

    void removeStack (int note)
    {
        int w = 0;
        for (int i = 0; i < nStack; ++i) if (stack[(size_t) i] != note) stack[(size_t) w++] = stack[(size_t) i];
        nStack = w;
    }
    void removeHeld (int note)
    {
        int w = 0;
        for (int i = 0; i < nHeld; ++i) if (held[(size_t) i].note != note) held[(size_t) w++] = held[(size_t) i];
        nHeld = w;
    }

    // ---- arpeggiator ----
    double arpBeatsPerStep() const
    {
        static const double beats[] = { 0.0, 0.125, 0.25, 1.0 / 6.0, 0.5, 1.0 / 3.0, 1.0, 2.0 };
        return beats[std::clamp (p.arpRate, 0, 7)];
    }
    double arpStepsPerSecond() const
    {
        if (p.arpRate == 0) return p.arpHz;
        return tr.bpm / 60.0 / arpBeatsPerStep();
    }
    void startArp()
    {
        arpActive = true; arpPos = 0;
        if (p.arpRate != 0 && tr.playing)
        {   // line the first step up with the host grid
            const double steps = tr.ppq / arpBeatsPerStep();
            arpPhase = (float) (steps - std::floor (steps));
            if (arpPhase < 0.001f) arpPhase = 1.f;
        }
        else arpPhase = 1.f;   // first step right away
    }
    void stopArp()
    {
        arpActive = false; gateLeft = -1; arpStep = -1;
        arpRelease();
    }
    void arpRelease()
    {
        gateLeft = -1;
        for (int i = 0; i < nArpOn; ++i) voiceOff (arpOn[(size_t) i], true);
        nArpOn = 0;
    }
    void arpTrigger (int gateSamples)
    {
        arpRelease();
        if (nHeld == 0) return;
        // build the sequence
        std::array<Held, kMaxHeld * 4> seq {};
        int len = 0;
        std::array<Held, kMaxHeld> base {};
        for (int i = 0; i < nHeld; ++i) base[(size_t) i] = held[(size_t) i];
        if (p.arpMode != 4)
            std::sort (base.begin(), base.begin() + nHeld, [] (const Held& a, const Held& b) { return a.note < b.note; });
        for (int o = 0; o < p.arpOct; ++o)
            for (int i = 0; i < nHeld; ++i)
                if (len < (int) seq.size()) seq[(size_t) len++] = { base[(size_t) i].note + 12 * o, base[(size_t) i].vel };

        if (p.arpMode == 5)   // Chord: every held note at once
        {
            for (int i = 0; i < len; ++i) { voiceOn (seq[(size_t) i].note, seq[(size_t) i].vel, true); markArp (seq[(size_t) i].note); }
        }
        else
        {
            int idx = 0;
            const int pos = arpPos++;
            switch (p.arpMode)
            {
                case 1: idx = len - 1 - pos % len; break;
                case 2: { const int cyc = len <= 1 ? 1 : 2 * len - 2, q = pos % cyc; idx = q < len ? q : cyc - q; break; }
                case 3: rngState = rngState * 1664525u + 1013904223u; idx = (int) ((rngState >> 8) % (uint32_t) len); break;
                default: idx = pos % len; break;
            }
            voiceOn (seq[(size_t) idx].note, seq[(size_t) idx].vel, true);
            markArp (seq[(size_t) idx].note);
            arpStep.store (idx);
        }
        gateLeft = p.arpGate >= 0.999f ? -1 : gateSamples;
    }
    void markArp (int note) { if (nArpOn < kMaxHeld * 4) arpOn[(size_t) nArpOn++] = note; }

    // ---- voice ----
    float renderVoice (Voice& v, float pwm, float attInc, float decInc, float relInc)
    {
        // pitch
        if (voiceLimit() == 1 && p.glideMs > 0.5f)
            v.curNote += ((float) v.note - v.curNote) * (1.f - std::exp (-1.f / (p.glideMs * 0.001f * (float) fs * 0.35f)));
        else v.curNote = (float) v.note;
        float semis = v.curNote + p.tune + p.fine * 0.01f + bend * 2.f;
        if (p.slide != 0.f)
        {
            const float len = p.slideMs * 0.001f * (float) fs;
            if ((float) v.slideAge < len) semis += p.slide * (1.f - (float) v.slideAge / len);
        }
        ++v.slideAge; ++v.age;
        const float vibDepth = p.vibCents + mod * 40.f;
        if (vibDepth > 0.f)
        {
            const float delay = p.vibDelayMs * 0.001f * (float) fs;
            const float ramp = std::clamp (((float) v.age - delay) / (0.12f * (float) fs), 0.f, 1.f);
            v.vibPhase += p.vibRate / (float) fs; if (v.vibPhase >= 1.f) v.vibPhase -= 1.f;
            semis += vibDepth * 0.01f * ramp * std::sin (6.2831853f * v.vibPhase);
        }
        const float f = 440.f * std::exp2 ((semis - 69.f) / 12.f);
        const float dt = std::clamp (f / (float) fs, 1e-5f, 0.45f);

        // oscillator
        float o = 0.f;
        if (p.wave == 0)
        {
            const float d = p.authentic ? snapDuty (p.duty)
                                        : std::clamp (p.duty + p.pwmDepth * 0.4f * pwm, 0.05f, 0.95f);
            o = v.ph < d ? 1.f : -1.f;
            if (! p.authentic)
            {
                o += polyBlep (v.ph, dt);
                float t2 = v.ph - d; if (t2 < 0.f) t2 += 1.f;
                o -= polyBlep (t2, dt);
            }
        }
        else if (p.wave == 1)
        {
            o = triangleOf (v.ph);
            if (p.authentic) o = quantise (o * 0.5f + 0.5f, 15.f) * 2.f - 1.f;
        }
        else
        {
            v.nAcc += std::min (f * 8.f / (float) fs, 4.f);
            const int tap = p.wave == 3 ? 6 : 1;
            while (v.nAcc >= 1.f)
            {
                v.nAcc -= 1.f;
                const unsigned b = (v.lfsr ^ (v.lfsr >> tap)) & 1u;
                v.lfsr = (uint16_t) ((v.lfsr >> 1) | (b << 14));
                v.nOut = (v.lfsr & 1u) ? 1.f : -1.f;
            }
            o = v.nOut;
        }
        v.ph += dt; if (v.ph >= 1.f) v.ph -= 1.f;
        if (p.sub > 0.f)
        {
            v.subPh += dt * 0.5f; if (v.subPh >= 1.f) v.subPh -= 1.f;
            float s = triangleOf (v.subPh);
            if (p.authentic) s = quantise (s * 0.5f + 0.5f, 15.f) * 2.f - 1.f;
            o = o * 0.7f + s * p.sub;
        }

        // envelope
        switch (v.stage)
        {
            case 1: v.level += attInc; if (v.level >= 1.f) { v.level = 1.f; v.stage = 2; } break;
            case 2: v.level -= decInc * (1.f - p.sustain);
                    if (v.level <= p.sustain) { v.level = p.sustain; v.stage = 3; } break;
            case 3: v.level = p.sustain; break;
            case 4: v.level -= relInc; if (v.level <= 0.f) { v.level = 0.f; v.stage = 0; } break;
            default: break;
        }
        if (v.stage == 3 && p.sustain <= 0.f) { v.level = 0.f; v.stage = 0; }
        float lv = v.level;
        if (p.authentic) lv = quantise (lv, 15.f);
        return o * lv * (0.35f + 0.65f * v.vel) * 0.8f;
    }

    double fs = 44100.0;
    Params p;
    Transport tr;
    std::array<Voice, kMaxVoices> voices {};
    std::array<Held, kMaxHeld> held {};
    std::array<int, kMaxHeld> stack {};
    std::array<int, kMaxHeld * 4> arpOn {};
    int nHeld = 0, nStack = 0, nArpOn = 0, arpPos = 0, gateLeft = -1;
    bool arpActive = false;
    float arpPhase = 0.f, pwmPhase = 0.f, bend = 0.f, mod = 0.f;
    float crushHold = 0, crushAcc = 0, toneState = 0, dcX = 0, dcY = 0, gainSmooth = 0.4f;
    int64_t orderCounter = 0;
    uint32_t rngState = 12345u;
};
} // namespace cs
