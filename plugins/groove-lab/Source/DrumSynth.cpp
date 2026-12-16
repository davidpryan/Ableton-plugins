#include "DrumSynth.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr double kTwoPi = 6.283185307179586;
const float kPan[8] = { 0.f, 0.f, -0.1f, 0.25f, 0.3f, -0.3f, 0.2f, -0.25f };
inline float noise(uint32_t& s) { s = s * 1664525u + 1013904223u; return (float)(int32_t) s * (1.0f / 2147483648.0f); }
// per kit: kick f0, kick f1, kick decay, tone drive, noise brightness (hp Hz), global decay scale
struct Kit { float kickF0, kickF1, kickDecay, drive, hatHp, decayScale, snareTone; };
const Kit kKits[3] = { { 50.f, 190.f, 0.28f, 1.3f, 7000.f, 1.0f, 190.f },
                       { 42.f, 150.f, 0.50f, 1.0f, 5200.f, 1.25f, 165.f },
                       { 55.f, 230.f, 0.22f, 3.0f, 8500.f, 0.8f, 215.f } };
}

void DrumSynth::prepare(double sr) {
    sr_ = sr > 0 ? sr : 44100.0;
    for (int i = 0; i < kVoices; ++i) { level_[(size_t) i] = 0.8f; decay_[(size_t) i] = 0.5f; }
    allOff();
}

void DrumSynth::setLane(int v, float level, float decay01) {
    if (v < 0 || v >= kVoices) return;
    level_[(size_t) v] = level;
    decay_[(size_t) v] = decay01;
}

int DrumSynth::voiceForNote(int n) {
    switch (n) {
        case 35: case 36: return 0;
        case 37: case 56: case 75: case 76: case 77: return 5;
        case 38: case 40: return 1;
        case 39: return 2;
        case 42: case 44: return 3;
        case 46: case 49: case 51: case 52: case 55: case 57: case 59: return 4;
        case 54: case 69: case 70: case 82: return 7;
        default: return 6;
    }
}

void DrumSynth::trigger(int voice, int velocity) {
    if (voice < 0 || voice >= kVoices) return;
    if (voice == 3) voices_[4].active = false;           // closed hat chokes the open hat
    auto& v = voices_[(size_t) voice];
    v.active = true; v.vel = velocity; v.t = 0;
    for (double& p : v.ph) p = 0;
    v.lp1 = v.lp2 = v.bp1 = v.bp2 = 0;
    v.rng = (seedCounter_ += 7919u) * 2654435761u + 1u;
}

void DrumSynth::allOff() { for (auto& v : voices_) v.active = false; }

float DrumSynth::renderVoice(int idx, Voice& v) {
    const Kit& k = kKits[kit_];
    const double dt = 1.0 / sr_, t = v.t;
    const float dec = k.decayScale * (0.35f + 1.3f * decay_[(size_t) idx]);   // 0.35x .. 1.65x
    float out = 0.f;
    const float n = noise(v.rng);
    auto lpCoef = [&](float fc) { return 1.f - std::exp(-(float) kTwoPi * fc / (float) sr_); };
    switch (idx) {
        case 0: {   // kick
            const double f = k.kickF0 + (k.kickF1 - k.kickF0) * std::exp(-t / 0.035);
            v.ph[0] += kTwoPi * f * dt;
            const float env = std::exp(-(float) t / (k.kickDecay * dec));
            out = std::tanh(k.drive * std::sin((float) v.ph[0]) * env) + 0.25f * n * std::exp(-(float) t / 0.003f);
            if (env < 0.0005f) v.active = false;
            break;
        }
        case 1: {   // snare
            v.ph[0] += kTwoPi * k.snareTone * dt;
            v.lp1 += lpCoef(2200.f) * (n - v.lp1);
            const float hp = n - v.lp1;
            out = 0.5f * std::sin((float) v.ph[0]) * std::exp(-(float) t / 0.07f) + 0.8f * hp * std::exp(-(float) t / (0.13f * dec));
            if (t > 0.9) v.active = false;
            break;
        }
        case 2: {   // clap
            v.lp1 += lpCoef(1800.f) * (n - v.lp1); v.lp2 += lpCoef(700.f) * (v.lp1 - v.lp2);
            const float band = v.lp1 - v.lp2;
            float env = 0.f;
            for (int b = 0; b < 3; ++b) if (t >= b * 0.011) env += std::exp(-(float)(t - b * 0.011) / 0.004f);
            if (t >= 0.033) env += 1.2f * std::exp(-(float)(t - 0.033) / (0.11f * dec));
            out = 3.f * band * env;
            if (t > 0.8) v.active = false;
            break;
        }
        case 3: case 4: {   // hats: six detuned squares + noise through a high-pass
            static const double fr[6] = { 205.3, 304.4, 369.6, 522.7, 540.0, 800.0 };
            float m = 0.f;
            for (int i = 0; i < 6; ++i) { v.ph[i] += fr[i] * dt * (kit_ == 1 ? 0.85 : 1.0); if (v.ph[i] >= 1.0) v.ph[i] -= 1.0; m += v.ph[i] < 0.5 ? 1.f : -1.f; }
            const float src = 0.12f * m + 0.5f * n;
            v.lp1 += lpCoef(k.hatHp) * (src - v.lp1);
            const float hp = src - v.lp1;
            const float tau = (idx == 3 ? 0.032f : 0.26f) * dec;
            out = hp * 1.4f * std::exp(-(float) t / tau);
            if (t > 6.0 * tau) v.active = false;
            break;
        }
        case 5: {   // rim
            v.ph[0] += kTwoPi * 1750.0 * dt; v.ph[1] += kTwoPi * 1120.0 * dt;
            out = (0.5f * std::sin((float) v.ph[0]) + 0.4f * std::sin((float) v.ph[1])) * std::exp(-(float) t / (0.012f * dec))
                + 0.4f * n * std::exp(-(float) t / 0.002f);
            if (t > 0.2) v.active = false;
            break;
        }
        case 6: {   // perc / tom
            const double f = 120.0 + 90.0 * std::exp(-t / 0.05);
            v.ph[0] += kTwoPi * f * dt;
            out = 0.9f * std::sin((float) v.ph[0]) * std::exp(-(float) t / (0.16f * dec)) + 0.1f * n * std::exp(-(float) t / 0.004f);
            if (t > 1.2) v.active = false;
            break;
        }
        default: {  // shaker
            v.lp1 += lpCoef(9000.f) * (n - v.lp1); v.lp2 += lpCoef(4000.f) * (v.lp1 - v.lp2);
            const float band = v.lp1 - v.lp2;
            const float att = std::min(1.f, (float) t / 0.012f);
            out = 3.f * band * att * std::exp(-(float) t / (0.055f * dec));
            if (t > 0.6) v.active = false;
            break;
        }
    }
    v.t += dt;
    const float g = (float) std::pow(v.vel / 127.0, 1.4);
    return out * g * level_[(size_t) idx];
}

void DrumSynth::render(float* L, float* R, int num) {
    for (int i = 0; i < kVoices; ++i) {
        auto& v = voices_[(size_t) i];
        if (!v.active) continue;
        const float pan = (kPan[i] + 1.f) * 0.25f * 3.14159265f;   // constant-power, centre = pi/4
        const float gl = std::cos(pan), gr = std::sin(pan);
        for (int s = 0; s < num && v.active; ++s) {
            const float x = 0.7f * renderVoice(i, v);
            L[s] += x * gl * 1.4142f;
            if (R) R[s] += x * gr * 1.4142f;
        }
    }
}
