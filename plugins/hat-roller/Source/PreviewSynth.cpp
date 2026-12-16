#include "PreviewSynth.h"
#include <cmath>
#include <algorithm>

namespace {
constexpr float kPi = 3.14159265358979f;
constexpr float kMetal[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f };
inline float nextNoise(uint32_t& s) {
    s = s * 1664525u + 1013904223u;
    return (float)(int32_t)s * (1.0f / 2147483648.0f);
}
}

void PreviewSynth::Biquad::setHighpass(float f, float q, float sr) {
    f = std::min(f, sr * 0.45f);
    const float w = 2 * kPi * f / sr, c = std::cos(w), a = std::sin(w) / (2 * q), n = 1 / (1 + a);
    b0 = (1 + c) * 0.5f * n; b1 = -(1 + c) * n; b2 = b0; a1 = -2 * c * n; a2 = (1 - a) * n;
}
void PreviewSynth::Biquad::setBandpass(float f, float q, float sr) {
    f = std::min(f, sr * 0.45f);
    const float w = 2 * kPi * f / sr, c = std::cos(w), a = std::sin(w) / (2 * q), n = 1 / (1 + a);
    b0 = a * n; b1 = 0; b2 = -a * n; a1 = -2 * c * n; a2 = (1 - a) * n;
}

void PreviewSynth::prepare(double sampleRate) {
    sr_ = sampleRate > 0 ? sampleRate : 44100.0;
    allNotesOff();
}

void PreviewSynth::setParams(int type, float tone01, float decay01, float vol01) {
    type_ = std::clamp(type, 0, (int)NumTypes - 1);
    tone_ = std::clamp(tone01, 0.f, 1.f);
    decay_ = std::clamp(decay01, 0.f, 1.f);
    vol_ = std::clamp(vol01, 0.f, 1.f);
}

void PreviewSynth::allNotesOff() {
    for (auto& v : voices_) { v.active = false; v.hp.reset(); v.bp.reset(); }
}

void PreviewSynth::noteOn(int note, int velocity) {
    const float sr = (float)sr_;
    // Closed-type hits choke any ringing open hat (like a real hat pedal)
    if (type_ == Closed || type_ == Click)
        for (auto& o : voices_) if (o.active && o.type == Open) o.released = true;

    Voice* v = nullptr;
    for (auto& c : voices_) if (!c.active) { v = &c; break; }
    if (!v) { // steal quietest, oldest as tie-break
        v = &voices_[0];
        for (auto& c : voices_) {
            const float a = c.env + c.envTail, b = v->env + v->envTail;
            if (a < b || (a == b && c.age < v->age)) v = &c;
        }
    }
    Voice& s = *v;
    s = Voice();
    s.active = true; s.note = note; s.type = type_; s.age = ++counter_;
    s.rng = (seedCounter_ = seedCounter_ * 1103515245u + 12345u) | 1u;

    const float vel = std::clamp(velocity, 1, 127) / 127.0f;
    s.gain = std::pow(vel, 1.4f) * vol_ * 0.55f;
    // note -> brightness: semitones above/below GM closed hat (42) shift filter & metal cluster
    const float bright = std::clamp(std::pow(2.0f, (note - 42) / 24.0f), 0.35f, 3.0f);
    const float toneK = 0.55f + tone_ * 1.1f; // 0.55..1.65
    for (int i = 0; i < 6; ++i) {
        float f = kMetal[i] * (0.9f + 0.5f * bright) * (0.9f + 0.3f * tone_);
        s.inc[i] = f / sr;
        s.phase[i] = (float)((i * 37) % 100) / 100.0f;
    }
    float tau = 0.05f, tail = 0.0f, tailTau = 0.1f;
    switch (type_) {
        case Closed:
            tau = 0.012f + decay_ * 0.07f; tail = 0.25f; tailTau = tau * 2.6f;
            s.hp.setHighpass(6200.f * bright * toneK, 0.8f, sr);
            s.noiseMix = 0.55f; s.metalMix = 0.75f;
            break;
        case Open:
            tau = 0.10f + decay_ * 0.55f; tail = 0.35f; tailTau = tau * 1.8f;
            s.hp.setHighpass(5600.f * bright * toneK, 0.7f, sr);
            s.noiseMix = 0.6f; s.metalMix = 0.7f;
            break;
        case Shaker:
            tau = 0.03f + decay_ * 0.09f; tail = 0.f;
            s.attack = 0.f; s.atkStep = 1.0f / (0.007f * sr);
            s.hp.setHighpass(2500.f * bright * toneK, 0.7f, sr);
            s.bp.setBandpass(6500.f * bright * toneK, 0.9f, sr); s.useBp = true;
            s.noiseMix = 1.0f; s.metalMix = 0.f;
            break;
        default: // Click
            tau = 0.003f + decay_ * 0.014f; tail = 0.f;
            s.hp.setHighpass(3500.f * bright * toneK, 0.9f, sr);
            s.bp.setBandpass(9000.f * toneK, 1.5f, sr); s.useBp = true;
            s.noiseMix = 0.8f; s.metalMix = 0.5f;
            break;
    }
    s.env = 1.0f; s.envTail = tail;
    s.decayCoef = std::exp(-1.0f / (tau * sr));
    s.tailCoef = tail > 0 ? std::exp(-1.0f / (tailTau * sr)) : 0.f;
    s.releaseCoef = std::exp(-1.0f / (0.012f * sr));
}

void PreviewSynth::noteOff(int note) {
    for (auto& v : voices_)
        if (v.active && v.note == note && v.type == Open && !v.released) v.released = true;
}

void PreviewSynth::render(float* left, float* right, int numSamples) {
    for (auto& v : voices_) {
        if (!v.active) continue;
        for (int n = 0; n < numSamples; ++n) {
            float noise = nextNoise(v.rng);
            float metal = 0;
            for (int i = 0; i < 6; ++i) {
                v.phase[i] += v.inc[i];
                if (v.phase[i] >= 1.f) v.phase[i] -= 1.f;
                metal += v.phase[i] < 0.5f ? 1.f : -1.f;
            }
            metal *= (1.0f / 6.0f);
            float x = v.hp.process(noise * v.noiseMix + metal * v.metalMix);
            if (v.useBp) x = x * 0.4f + v.bp.process(x) * 1.6f;
            float e = v.env + v.envTail;
            if (v.type == Shaker) { if (v.attack < 1.f) v.attack = std::min(1.f, v.attack + v.atkStep); e *= v.attack; }
            float y = std::tanh(x * e * v.gain * 2.2f);
            left[n] += y;
            if (right) right[n] += y;

            v.env *= v.released ? v.releaseCoef : v.decayCoef;
            v.envTail *= v.released ? v.releaseCoef : v.tailCoef;
            if (v.env + v.envTail < 0.0005f) { v.active = false; break; }
        }
    }
}
