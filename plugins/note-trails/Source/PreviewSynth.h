// A small plucky synth so the echo trail is audible before it is routed to an instrument. No allocation.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

class PreviewSynth {
public:
    void prepare(double sampleRate) { sr = sampleRate > 0 ? sampleRate : 44100.0; voices = {}; }
    // wave: 0 saw, 1 square, 2 triangle; tone, decay and volume are 0..1.
    void setParams(int w, float tone, float decay, float vol) {
        wave = w;
        volume = vol;
        const double hz = 250.0 * std::pow(40.0, (double) tone);
        cutoff = (float) (1.0 - std::exp(-6.283185307 * std::min(hz, sr * 0.45) / sr));
        decayCoef = (float) std::exp(-1.0 / (sr * (0.08 + 2.5 * decay * decay)));
        releaseCoef = (float) std::exp(-1.0 / (sr * 0.03));
    }
    void noteOn(int note, int velocity) {
        Voice* v = &voices[0];
        for (auto& x : voices) if (x.env < v->env) v = &x;
        // the quietest voice is reused; its filter state is kept so stealing does not click
        v->note = note; v->gate = true; v->attack = true;
        v->inc = 440.0 * std::pow(2.0, (note - 69) / 12.0) / sr;
        v->level = 0.25f + 0.75f * (float) velocity / 127.f;
    }
    void noteOff(int note) { for (auto& v : voices) if (v.note == note) { v.gate = false; v.attack = false; } }
    void allNotesOff() { for (auto& v : voices) { v.gate = false; v.attack = false; } }

    void render(float* l, float* r, int n) {
        for (auto& v : voices) {
            if (v.env < 1e-5f && !v.attack) { v.env = 0.f; continue; }
            for (int i = 0; i < n; ++i) {
                if (v.attack) { v.env += (float) (1.0 / (0.002 * sr)); if (v.env >= 1.f) { v.env = 1.f; v.attack = false; } }
                else v.env *= v.gate ? decayCoef : releaseCoef;
                const float t = (float) v.phase;
                const float raw = wave == 1 ? (t < 0.5f ? 0.6f : -0.6f) : wave == 2 ? 4.f * std::fabs(t - 0.5f) - 1.f : 2.f * t - 1.f;
                v.phase += v.inc; if (v.phase >= 1.0) v.phase -= 1.0;
                v.lp1 += cutoff * (raw - v.lp1);
                v.lp2 += cutoff * (v.lp1 - v.lp2);
                const float out = v.lp2 * v.env * v.level * volume * 0.35f;
                l[i] += out;
                if (r != nullptr) r[i] += out;
            }
        }
    }

private:
    struct Voice { double phase = 0, inc = 0; float env = 0, level = 0, lp1 = 0, lp2 = 0; int note = -1; bool gate = false, attack = false; };
    std::array<Voice, 6> voices {};
    double sr = 44100.0;
    int wave = 0;
    float volume = 0.6f, cutoff = 0.3f, decayCoef = 0.9999f, releaseCoef = 0.999f;
};
