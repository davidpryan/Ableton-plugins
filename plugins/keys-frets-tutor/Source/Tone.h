// A small polyphonic tone generator for monitoring played notes and for the "Hear it" demos.
#pragma once
#include <array>
#include <cmath>
#include <cstdint>

namespace kft
{
class Tone
{
public:
    static constexpr int MaxVoices = 24, MaxEvents = 48;
    void prepare (double rate)
    {
        sr = rate; allOff();
        decayMul = (float) std::exp (-1.0 / (rate * 0.9)); releaseMul = (float) std::exp (-1.0 / (rate * 0.07));
        for (auto& v : voices) v = Voice();
        for (auto& e : events) e.active = false;
        pos = 0;
    }
    void allOff() { for (auto& v : voices) v.held = false; for (auto& e : events) e.active = false; }
    void noteOn (int note, float vel)
    {
        Voice* slot = nullptr;
        for (auto& v : voices) if (! v.on) { slot = &v; break; }
        if (! slot) { slot = &voices[0]; for (auto& v : voices) if (v.env < slot->env) slot = &v; }
        slot->on = true; slot->held = true; slot->note = note; slot->ph = 0;
        slot->inc = 440.0 * std::pow (2.0, (note - 69) / 12.0) / sr;
        slot->vel = 0.25f + 0.4f * vel; slot->env = 0; slot->attack = true; slot->h = 1.f;
    }
    void noteOff (int note) { for (auto& v : voices) if (v.on && v.held && v.note == note) v.held = false; }

    // Schedule a demo: notes one after another (gapMs apart) or as a chord. Replaces any earlier demo.
    void schedule (const int* notes, int count, int gapMs, int lenMs, bool chord)
    {
        for (auto& e : events) e.active = false;
        for (auto& v : voices) v.held = false;
        pos = 0;
        count = count < MaxEvents ? count : MaxEvents;
        for (int i = 0; i < count; ++i)
        {
            auto& e = events[(size_t) i];
            e.note = notes[i]; e.start = chord ? 0 : (int64_t) (sr * 0.001 * gapMs * i);
            e.end = e.start + (int64_t) (sr * 0.001 * lenMs); e.on = false; e.active = true;
        }
    }
    bool busy() const { for (auto& v : voices) if (v.on) return true; for (auto& e : events) if (e.active) return true; return false; }

    void process (float* l, float* r, int n, float gain)
    {
        for (int i = 0; i < n; ++i, ++pos)
        {
            for (auto& e : events)
            {
                if (! e.active) continue;
                if (! e.on && pos >= e.start) { noteOn (e.note, 0.7f); e.on = true; }
                if (e.on && pos >= e.end) { noteOff (e.note); e.active = false; }
            }
            float s = 0;
            for (auto& v : voices)
            {
                if (! v.on) continue;
                if (v.attack) { v.env += 1.f / (float) (sr * 0.003); if (v.env >= 1.f) { v.env = 1.f; v.attack = false; } }
                else v.env *= v.held ? decayMul : releaseMul;
                v.h *= v.held ? 0.99985f : 0.999f;
                if (! v.attack && v.env < 1e-4f) { v.on = false; continue; }
                const double p = v.ph * 6.283185307179586;
                const float w = (float) std::sin (p) + 0.45f * v.h * (float) std::sin (2 * p) + 0.2f * v.h * v.h * (float) std::sin (3 * p);
                s += w * v.env * v.vel * 0.35f;
                v.ph += v.inc; if (v.ph >= 1.0) v.ph -= 1.0;
            }
            s *= gain;
            l[i] += s; r[i] += s;
        }
    }

private:
    struct Voice { bool on = false, held = false, attack = false; int note = 0; double ph = 0, inc = 0; float env = 0, vel = 0, h = 1; };
    struct Evt { bool active = false, on = false; int note = 0; int64_t start = 0, end = 0; };
    std::array<Voice, MaxVoices> voices;
    std::array<Evt, MaxEvents> events;
    double sr = 44100; float decayMul = 0.999f, releaseMul = 0.99f; int64_t pos = 0;
};
}
