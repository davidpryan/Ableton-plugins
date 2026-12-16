#include "DrumSynth.h"
#include <algorithm>
#include <cmath>

void DrumSynth::prepare(double sr) { sr_ = sr > 1000 ? sr : 44100.0; for (auto& v : v_) v.active = false; }
void DrumSynth::allNotesOff() { for (auto& v : v_) v.active = false; }

void DrumSynth::noteOn(int note, int vel) {
    int type = -1; float freq = 0;
    switch (note) {
        case 35: case 36: type = 0; break;
        case 37: type = 7; break;
        case 38: case 40: type = 1; break;
        case 39: type = 2; break;
        case 42: case 44: type = 3; break;
        case 46: type = 4; break;
        case 41: case 43: case 45: case 47: case 48: case 50: type = 5; freq = 70.f + (float) (note - 41) * 13.f; break;
        case 49: case 52: case 55: case 57: case 51: case 59: type = 6; break;
        case 70: case 69: case 54: type = 8; break;
        default: break;
    }
    if (type < 0) return;
    // monophonic hats: a closed hat chokes an open hat
    if (type == 3) for (auto& v : v_) if (v.active && v.type == 4) v.active = false;
    auto& v = v_[(size_t) next_]; next_ = (next_ + 1) % kVoices;
    v = Voice();
    v.active = true; v.type = type; v.amp = (float) std::clamp(vel, 1, 127) / 127.f; v.freq = freq;
    v.rng = 0x1234567u + (uint32_t) note * 7919u + (uint32_t) (next_ * 131);
}

void DrumSynth::render(float* l, float* r, int n) {
    const double dt = 1.0 / sr_;
    for (auto& v : v_) {
        if (!v.active) continue;
        for (int i = 0; i < n; ++i) {
            v.rng ^= v.rng << 13; v.rng ^= v.rng >> 17; v.rng ^= v.rng << 5;
            const float noise = (float) (v.rng >> 8) / 8388608.f - 1.f;
            float s = 0.f, env = 0.f;
            const float t = (float) v.t;
            switch (v.type) {
                case 0: {                                            // kick: pitch drop sine
                    const double f = 45.0 + 110.0 * std::exp(-t * 28.0);
                    v.phase += f * dt; env = std::exp(-t * 7.5f);
                    s = (float) std::sin(6.2831853 * v.phase) * env;
                    if (t > 0.45f) v.active = false; break; }
                case 1: {                                            // snare: tone + noise
                    v.phase += 190.0 * dt; env = std::exp(-t * 18.f);
                    v.hp += 0.4f * (noise - v.hp);
                    s = ((float) std::sin(6.2831853 * v.phase) * 0.35f + (noise - v.hp) * 0.7f) * env;
                    if (t > 0.3f) v.active = false; break; }
                case 2: {                                            // clap: three quick noise bursts
                    const float e1 = std::exp(-std::fmod(t, 0.012f) * 300.f) * (t < 0.036f ? 1.f : 0.f);
                    env = e1 + std::exp(-(t - 0.036f) * 22.f) * (t >= 0.036f ? 1.f : 0.f);
                    v.hp += 0.3f * (noise - v.hp);
                    s = (noise - v.hp) * env * 0.8f;
                    if (t > 0.3f) v.active = false; break; }
                case 3: case 4: case 8: {                            // hats / shaker
                    const float decay = v.type == 3 ? 55.f : (v.type == 4 ? 7.f : 30.f);
                    env = std::exp(-t * decay);
                    v.hp += 0.55f * (noise - v.hp);
                    s = (noise - v.hp) * env * 0.5f;
                    if (t > (v.type == 4 ? 0.6f : 0.15f)) v.active = false; break; }
                case 5: {                                            // tom
                    const double f = v.freq * (1.0 + 0.6 * std::exp(-t * 20.0));
                    v.phase += f * dt; env = std::exp(-t * 9.f);
                    s = (float) std::sin(6.2831853 * v.phase) * env;
                    if (t > 0.5f) v.active = false; break; }
                case 6: {                                            // crash
                    env = std::exp(-t * 2.8f);
                    v.hp += 0.5f * (noise - v.hp);
                    s = (noise - v.hp) * env * 0.5f;
                    if (t > 1.8f) v.active = false; break; }
                default: {                                           // rim / cross-stick
                    v.phase += 900.0 * dt; env = std::exp(-t * 90.f);
                    s = ((float) std::sin(6.2831853 * v.phase) * 0.5f + noise * 0.4f) * env;
                    if (t > 0.1f) v.active = false; break; }
            }
            s *= v.amp * vol_ * 0.8f;
            l[i] += s; r[i] += s;
            v.t += dt;
        }
    }
}
