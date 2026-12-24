// Small polyphonic preview synth so chords are audible without loading an instrument.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>

class PreviewSynth {
public:
    void prepare(double sampleRate) { sr = sampleRate; reset(); }
    void reset() { for (auto& v : voices) v = {}; }
    void noteOn(int note, int velocity) {
        Voice* pick = &voices[0];
        for (auto& v : voices) {                    // same note, then a silent voice, then the quietest
            if (v.note == note) { pick = &v; break; }
            if (v.env + (v.gate ? 1.f : 0.f) < pick->env + (pick->gate ? 1.f : 0.f)) pick = &v;
        }
        const float env = pick->env;
        *pick = {};
        pick->env = env;
        pick->note = note;
        pick->gate = true;
        pick->level = 0.3f + 0.7f * (float) velocity / 127.f;
        pick->step = 440.0 * std::pow(2.0, (note - 69) / 12.0) / sr;
        pick->bright = 1.f;
    }
    void noteOff(int note) { for (auto& v : voices) if (v.note == note) v.gate = false; }
    void allOff() { for (auto& v : voices) v.gate = false; }
    void render(float* l, float* r, int n, float volume, float tone, float release) {
        const float atk = 1.f - std::exp(-1.f / (float) (0.006 * sr));
        const float sus = std::exp(-1.f / (float) (2.5 * sr));
        const float rel = std::exp(-1.f / (float) ((0.03 + release * release * 2.0) * sr));
        const float dull = std::exp(-1.f / (float) (0.5 * sr));
        const float base = 0.02f + tone * tone * 0.3f;
        for (auto& v : voices) {
            if (!v.gate && v.env < 1.0e-5f) { v.env = 0.f; continue; }
            const float pan = 0.5f + 0.35f * std::sin((float) v.note * 1.7f);
            for (int i = 0; i < n; ++i) {
                v.env = v.gate ? v.env + (v.level - v.env) * atk : v.env * rel;
                if (v.gate) v.level *= sus;
                v.bright *= dull;
                v.a += v.step; if (v.a >= 1.0) v.a -= 1.0;
                v.b += v.step * 1.0035; if (v.b >= 1.0) v.b -= 1.0;
                const float raw = (float) (std::abs(v.a * 4.0 - 2.0) - 1.0) + 0.5f * blep(v.b, v.step * 1.0035);
                const float k = std::min(0.9f, base + 0.25f * v.bright * (0.3f + tone) + (float) v.step * 4.f);
                v.z += k * (raw - v.z);
                const float out = v.z * v.env * volume * 0.16f;
                l[i] += out * (r != nullptr ? 2.f * (1.f - pan) : 1.f);
                if (r != nullptr) r[i] += out * 2.f * pan;
            }
        }
    }

private:
    static float blep(double ph, double dt) {
        double s = 2.0 * ph - 1.0;
        if (ph < dt) { const double x = ph / dt; s -= x + x - x * x - 1.0; }
        else if (ph > 1.0 - dt) { const double x = (ph - 1.0) / dt; s -= x * x + x + x + 1.0; }
        return (float) s;
    }
    struct Voice {
        int note = -1;
        bool gate = false;
        float env = 0.f, level = 0.f, bright = 0.f, z = 0.f;
        double a = 0.25, b = 0.0, step = 0.0;
    };
    std::array<Voice, 24> voices {};
    double sr = 44100.0;
};
