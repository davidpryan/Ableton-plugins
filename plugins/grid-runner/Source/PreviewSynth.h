// One-voice preview synth so patterns are audible without loading an instrument. The curve opens its filter.
#pragma once
#include <algorithm>
#include <cmath>

class PreviewSynth {
public:
    void prepare(double sampleRate) { sr = sampleRate; reset(); }
    void reset() { note = -1; gate = false; env = 0.f; ic1 = ic2 = 0.f; freq = target = 110.f; }
    void noteOn(int n, int vel) {
        target = 440.f * std::pow(2.f, (n - 69) / 12.f);
        if (!gate) { freq = target; fenv = 1.f; }      // overlapping notes glide
        note = n; gate = true; level = 0.35f + 0.65f * vel / 127.f;
    }
    void noteOff(int n) { if (n == note) gate = false; }
    void allOff() { gate = false; }
    // tone, release: 0..1. mod: curve value 0..1, or negative when the curve is off.
    void render(float* l, float* r, int n, float volume, float tone, float release, float mod) {
        const float glide = 1.f - std::exp(-1.f / (float) (0.025 * sr));
        const float atk = 1.f - std::exp(-1.f / (float) (0.004 * sr));
        const float rel = std::exp(-1.f / (float) ((0.02 + release * release * 1.5) * sr));
        const float fdec = std::exp(-1.f / (float) (0.18 * sr));
        for (int i = 0; i < n; ++i) {
            if (!gate && env < 1.0e-5f) { env = 0.f; ic1 = ic2 = 0.f; return; }
            freq += (target - freq) * glide;
            env = gate ? env + (level - env) * atk : env * rel;
            fenv *= fdec;
            ph += freq / sr; if (ph >= 1.0) ph -= 1.0;
            const float dt = (float) (freq / sr);
            float saw = (float) (2.0 * ph - 1.0);
            const float t = (float) ph;                 // polyBLEP at the wrap
            if (t < dt) { const float x = t / dt; saw -= x + x - x * x - 1.f; }
            else if (t > 1.f - dt) { const float x = (t - 1.f) / dt; saw -= x * x + x + x + 1.f; }
            const float open = mod >= 0.f ? mod : 0.45f;
            const float cut = std::min((float) sr * 0.45f, 80.f * std::pow(2.f, tone * 3.f + open * 4.f + fenv * 1.5f));
            const float g = std::tan(3.14159265f * cut / (float) sr), k = 0.45f;
            const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1;
            const float v3 = saw - ic2, v1 = a1 * ic1 + a2 * v3, v2 = ic2 + a2 * ic1 + g * a2 * v3;
            ic1 = 2.f * v1 - ic1; ic2 = 2.f * v2 - ic2;
            const float out = std::tanh(v2 * env) * volume * 0.6f;
            l[i] += out; if (r != nullptr) r[i] += out;
        }
    }

private:
    double sr = 44100.0, ph = 0.0;
    float freq = 110.f, target = 110.f, env = 0.f, level = 1.f, fenv = 0.f, ic1 = 0.f, ic2 = 0.f;
    int note = -1;
    bool gate = false;
};
