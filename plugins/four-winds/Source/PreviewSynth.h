// A small polyphonic pluck so the lines are audible without loading an instrument.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

class PreviewSynth {
public:
    void prepare(double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& v : voices) v = Voice {}; }
    void noteOn(int note, int velocity, int line) {
        Voice* slot = &voices[0];
        for (auto& v : voices) {
            if (v.env < 1.0e-4f && !v.gate) { slot = &v; break; }
            if (v.age < slot->age) slot = &v;
        }
        *slot = Voice {};
        slot->note = note; slot->gate = true; slot->age = ++counter;
        slot->inc = 440.0 * std::pow(2.0, (note - 69) / 12.0) / sr;
        slot->level = 0.04f + 0.2f * (float) velocity / 127.f;
        slot->pan = 0.5f + 0.22f * (float) ((line & 3) - 1.5f) / 1.5f;
        slot->bright = 1.f;
    }
    void noteOff(int note) { for (auto& v : voices) if (v.gate && v.note == note) v.gate = false; }
    void allOff() { for (auto& v : voices) v.gate = false; }
    void render(float* l, float* r, int n, float volume, float tone) {
        const float atk = 1.f - std::exp(-1.f / (float) (0.004 * sr));
        const float rel = std::exp(-1.f / (float) (0.12 * sr));
        const float decay = std::exp(-1.f / (float) (0.9 * sr));
        const float fdec = std::exp(-1.f / (float) (0.14 * sr));
        for (auto& v : voices) {
            if (!v.gate && v.env < 1.0e-4f) continue;
            for (int i = 0; i < n; ++i) {
                if (v.gate) {
                    if (!v.peaked) { v.env += atk * (1.1f - v.env); if (v.env >= 1.f) v.peaked = true; }
                    else v.env = 0.25f + (v.env - 0.25f) * decay;
                } else v.env *= rel;
                v.phase += v.inc; if (v.phase >= 1.0) v.phase -= 1.0;
                v.bright *= fdec;
                const float p = (float) v.phase * 6.2831853f;
                const float index = (0.3f + tone * 2.2f) * (0.25f + v.bright);
                const float s = std::sin(p + index * std::sin(2.f * p)) * v.env * v.level * volume;
                l[i] += s * (1.f - v.pan) * 1.6f;
                if (r != nullptr) r[i] += s * v.pan * 1.6f;
            }
        }
    }
private:
    struct Voice {
        int note = -1; bool gate = false, peaked = false; uint32_t age = 0;
        double phase = 0.0, inc = 0.0; float env = 0.f, level = 0.f, bright = 0.f, pan = 0.5f;
    };
    std::array<Voice, 24> voices {};
    double sr = 44100.0;
    uint32_t counter = 0;
};
