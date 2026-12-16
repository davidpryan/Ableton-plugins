#include "PolySynth.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr double kTwoPi = 6.283185307179586;
inline float polyBlep(double t, double dt) {
    if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
    if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
    return 0.f;
}
inline float saw(double p, double dt) { return (float) (2.0 * p - 1.0) - polyBlep(p, dt); }
inline float sqr(double p, double dt) {
    float v = p < 0.5 ? 1.f : -1.f;
    v += polyBlep(p, dt);
    double q = p + 0.5; if (q >= 1.0) q -= 1.0;
    v -= polyBlep(q, dt);
    return v;
}
inline double wrap(double p) { return p - std::floor(p); }
}

void PolySynth::prepare(double sr) { sr_ = sr > 1000 ? sr : 44100.0; allNotesOff(); }

void PolySynth::setParams(int wave, float cutoff, float attack, float release, float vol) {
    wave_ = std::clamp(wave, 0, (int) NumWaves - 1);
    cutoff_ = std::clamp(cutoff, 0.f, 1.f); attack_ = std::clamp(attack, 0.f, 1.f);
    release_ = std::clamp(release, 0.f, 1.f); vol_ = std::clamp(vol, 0.f, 1.f);
}

void PolySynth::noteOn(int note, int vel) {
    Voice* slot = nullptr;
    for (auto& v : v_) if (!v.active) { slot = &v; break; }
    if (!slot) { uint32_t oldest = 0xFFFFFFFFu; for (auto& v : v_) if (v.age < oldest) { oldest = v.age; slot = &v; } }
    Voice& v = *slot;
    v = Voice {};
    v.active = true; v.note = note; v.wave = wave_; v.age = ++counter_;
    v.inc = 440.0 * std::pow(2.0, (note - 69) / 12.0) / sr_;
    v.p1 = (double) ((counter_ * 37u) % 100) / 100.0; v.p2 = (double) ((counter_ * 61u) % 100) / 100.0; v.p3 = 0;
    v.gain = 0.12f * (0.3f + 0.7f * (float) std::clamp(vel, 1, 127) / 127.f);
    v.pan = 0.25f + 0.5f * (float) ((note * 7) % 12) / 11.f;
    v.fenv = 1.f; v.fm = 1.f;
}

void PolySynth::noteOff(int note) { for (auto& v : v_) if (v.active && !v.released && v.note == note) v.released = true; }
void PolySynth::allNotesOff() { for (auto& v : v_) v = Voice {}; }

void PolySynth::render(float* L, float* R, int n) {
    const float atkMs = 2.f + attack_ * attack_ * 1500.f, relMs = 15.f + release_ * release_ * 3000.f;
    const float atkStep = 1.f / (float) (atkMs * 0.001 * sr_), relCoef = std::exp(-1.f / (float) (relMs * 0.001 * sr_));
    for (auto& v : v_) {
        if (!v.active) continue;
        const double dt = v.inc;
        // cutoff mapped exponentially 80 Hz .. 12 kHz (+ envelope for plucks)
        const float baseHz = 80.f * std::pow(150.f, cutoff_);
        const float velComp = 0.6f + 0.4f * v.gain / 0.12f;
        for (int i = 0; i < n; ++i) {
            // envelope
            if (v.released) { v.env *= relCoef; if (v.env < 1e-4f) { v.active = false; break; } }
            else {
                if (v.env < 1.f && v.wave != Pluck) v.env = std::min(1.f, v.env + atkStep);
                else if (v.wave == Pluck) v.env = std::min(1.f, v.env + std::max(atkStep, 0.01f));
            }
            float s = 0.f, shape = 1.f;
            switch (v.wave) {
                case Pad: {
                    s = 0.5f * (saw(v.p1, dt) + saw(v.p2, dt * 1.006)) ; v.p1 = wrap(v.p1 + dt * 0.997); v.p2 = wrap(v.p2 + dt * 1.006);
                    // note: p2 phase increments by its detuned rate
                    break; }
                case Keys: {
                    v.fm *= 0.99992f; shape = 0.55f + 0.45f * v.fm;
                    s = 0.55f * saw(v.p1, dt) + 0.35f * sqr(v.p2, dt * 2.0); v.p1 = wrap(v.p1 + dt); v.p2 = wrap(v.p2 + dt * 2.0);
                    break; }
                case Pluck: {
                    v.fm *= 0.99985f; v.amp = v.fm; shape = 0.15f + 0.85f * v.fm;
                    s = saw(v.p1, dt) * (0.2f + 0.8f * v.fm); v.p1 = wrap(v.p1 + dt);
                    break; }
                case Organ: {
                    s = 0.5f * (float) std::sin(kTwoPi * v.p1) + 0.3f * (float) std::sin(kTwoPi * v.p2) + 0.2f * (float) std::sin(kTwoPi * v.p3);
                    v.p1 = wrap(v.p1 + dt); v.p2 = wrap(v.p2 + dt * 2.0); v.p3 = wrap(v.p3 + dt * 4.0);
                    break; }
                default: {
                    v.fm *= 0.99990f;
                    const float mod = (float) std::sin(kTwoPi * v.p2) * (0.4f + 2.4f * v.fm);
                    s = (float) std::sin(kTwoPi * v.p1 + mod); v.p1 = wrap(v.p1 + dt); v.p2 = wrap(v.p2 + dt * 3.0);
                    break; }
            }
            float lim = v.wave == Pluck ? shape : 1.f;
            const float hz = std::clamp(baseHz * (v.wave == Keys ? shape : lim) * (0.5f + velComp), 40.f, (float) (sr_ * 0.45));
            const float g = 1.f - std::exp(-(float) (kTwoPi * hz / sr_));
            v.z1 += g * (s - v.z1); v.z2 += g * (v.z1 - v.z2);          // two-pole low-pass
            const float out = v.z2 * v.env * v.gain * vol_ * 2.0f;
            if (L) L[i] += out * (1.f - v.pan) * 1.4f;
            if (R) R[i] += out * v.pan * 1.4f;
        }
        if (!std::isfinite(v.z1) || !std::isfinite(v.z2)) v = Voice {};
    }
}
