// A small synthesised kit so Drum Terrain can be heard without another instrument.
#pragma once
#include "Engine/TerrainEngine.h"
#include <cmath>
#include <cstdint>

class PreviewKit {
public:
    void prepare(double sampleRate) { sr = sampleRate; for (auto& v : voices) v = {}; }

    // Voice per output: kick, snare, closed hat, clap, low tom, rim, open hat, high tom.
    void hit(int output, int velocity) {
        if (output < 0 || output >= dt::kOutputs) return;
        auto& v = voices[output];
        v.t = 0.0; v.phase = 0.0; v.hp = 0.f; v.last = 0.f;
        v.gain = 0.2f + 0.8f * (float) velocity / 127.f;
        v.active = true;
        if (output == 2) voices[6].active = false;   // closed hat chokes open hat
    }

    void render(float* left, float* right, int n, float volume) {
        static const float pan[dt::kOutputs] = { 0.f, 0.05f, 0.25f, -0.15f, -0.3f, -0.2f, 0.3f, 0.3f };
        static const double decay[dt::kOutputs] = { 0.13, 0.09, 0.028, 0.08, 0.15, 0.02, 0.16, 0.11 };
        for (int l = 0; l < dt::kOutputs; ++l) {
            auto& v = voices[l];
            if (!v.active) continue;
            for (int i = 0; i < n; ++i) {
                const float env = (float) std::exp(-v.t / decay[l]);
                if (env < 0.001f) { v.active = false; break; }
                const float s = sample(v, l) * env * v.gain * volume * 0.5f;
                left[i] += s * (1.f - pan[l]);
                right[i] += s * (1.f + pan[l]);
                v.t += 1.0 / sr;
            }
        }
    }

private:
    struct Voice {
        bool active = false;
        double t = 0, phase = 0;
        float gain = 0, hp = 0, last = 0;
        uint32_t rng = 0x2545f491u;
    };

    float noise(Voice& v) {
        v.rng ^= v.rng << 13; v.rng ^= v.rng >> 17; v.rng ^= v.rng << 5;
        return (float) (v.rng & 0xffff) / 32768.f - 1.f;
    }
    float highpassed(Voice& v, float x, float coef) {
        v.hp = coef * (v.hp + x - v.last);
        v.last = x;
        return v.hp;
    }
    float tone(double& phase, double hz) {
        phase += hz / sr;
        phase -= std::floor(phase);
        return (float) std::sin(phase * 6.283185307179586);
    }
    float sample(Voice& v, int output) {
        switch (output) {
            case 0: return tone(v.phase, 46.0 + 130.0 * std::exp(-v.t / 0.022)) * 1.4f;
            case 1: return 0.6f * tone(v.phase, 192.0) + 0.6f * highpassed(v, noise(v), 0.75f);
            case 2: case 6: return highpassed(v, noise(v), 0.33f) * 0.9f;
            case 3: {
                const float burst = v.t < 0.027 ? (std::fmod(v.t, 0.009) < 0.004 ? 1.f : 0.15f) : 0.8f;
                return highpassed(v, noise(v), 0.8f) * burst;
            }
            case 4: return tone(v.phase, 110.0 + 60.0 * std::exp(-v.t / 0.04));
            case 5: return 0.8f * tone(v.phase, 1700.0);
            default: return tone(v.phase, 175.0 + 80.0 * std::exp(-v.t / 0.035));
        }
    }

    Voice voices[dt::kOutputs];
    double sr = 44100.0;
};
