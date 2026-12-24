// A small synthesised drum kit so Drum Lanes can be heard without another instrument.
#pragma once
#include "Engine/LaneEngine.h"
#include <cmath>

class PreviewKit {
public:
    void prepare(double sampleRate) { sr = sampleRate; for (auto& v : voices) v = {}; }

    void hit(int lane, int velocity) {
        if (lane < 0 || lane >= dl::kLanes) return;
        auto& v = voices[lane];
        v.t = 0.0; v.phase = 0.0; v.phase2 = 0.0; v.hp = 0.f; v.last = 0.f;
        v.gain = 0.25f + 0.75f * (float) velocity / 127.f;
        v.active = true;
        if (lane == 3) voices[4].active = false;   // closed hat chokes open hat
    }

    void stop() { for (auto& v : voices) v.active = false; }

    void render(float* left, float* right, int n, float volume) {
        static const float pan[dl::kLanes] = { 0.f, 0.05f, -0.1f, 0.25f, 0.3f, -0.3f, -0.2f, 0.35f };
        static const double decay[dl::kLanes] = { 0.13, 0.09, 0.08, 0.025, 0.18, 0.14, 0.018, 0.09 };
        for (int l = 0; l < dl::kLanes; ++l) {
            auto& v = voices[l];
            if (!v.active) continue;
            for (int i = 0; i < n; ++i) {
                const float env = (float) std::exp(-v.t / decay[l]);
                if (env < 0.001f) { v.active = false; break; }
                const float s = sample(v, l) * env * v.gain * volume * 0.5f;
                if (left) left[i] += s * (1.f - pan[l]);
                if (right) right[i] += s * (1.f + pan[l]);
                v.t += 1.0 / sr;
            }
        }
    }

private:
    struct Voice {
        bool active = false;
        double t = 0, phase = 0, phase2 = 0;
        float gain = 0, hp = 0, last = 0;
        uint32_t rng = 0x1234567u;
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

    float sample(Voice& v, int lane) {
        switch (lane) {
            case 0: return tone(v.phase, 48.0 + 120.0 * std::exp(-v.t / 0.025)) * 1.4f;
            case 1: return 0.6f * tone(v.phase, 185.0) + 0.6f * highpassed(v, noise(v), 0.75f);
            case 2: {   // three quick bursts then a tail
                const float burst = v.t < 0.027 ? (std::fmod(v.t, 0.009) < 0.004 ? 1.f : 0.15f) : 0.8f;
                return highpassed(v, noise(v), 0.8f) * burst;
            }
            case 3: case 4: return highpassed(v, noise(v), 0.35f) * 0.9f;
            case 5: return tone(v.phase, 105.0 + 60.0 * std::exp(-v.t / 0.04));
            case 6: return 0.8f * tone(v.phase, 1750.0);
            default: {
                const float a = tone(v.phase, 540.0) > 0 ? 0.3f : -0.3f;
                const float b = tone(v.phase2, 800.0) > 0 ? 0.3f : -0.3f;
                return a + b;
            }
        }
    }

    Voice voices[dl::kLanes];
    double sr = 44100.0;
};
