#include "PreviewSynth.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kTwoPi = 6.28318530718f;
float polyBlep(float t, float dt)
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}
}

void PreviewSynth::prepare(double sampleRate)
{
    sr_ = sampleRate > 0 ? sampleRate : 44100.0;
    allNotesOff();
    for (auto& v : v_) v = Voice {};
    for (auto& d : d_) d = Drum {};
}

void PreviewSynth::setParams(int wave, float tone01, float glide01, int bendRange)
{
    wave_ = std::clamp(wave, 0, (int) NumWaves - 1);
    tone_ = std::clamp(tone01, 0.f, 1.f);
    glide_ = std::clamp(glide01, 0.f, 1.f);
    bendRange_ = std::clamp(bendRange, 1, 48);
}

void PreviewSynth::noteOn(int note, int velocity, int drumClass)
{
    const float vel = std::clamp(velocity, 1, 127) / 127.f;
    if (drumClass >= 0) {
        Drum* slot = &d_[0];
        for (auto& d : d_) { if (!d.active) { slot = &d; break; } if (d.t > slot->t) slot = &d; }
        *slot = Drum {};
        slot->active = true;
        slot->cls = drumClass;
        slot->vel = vel;
        return;
    }
    const float f = 440.f * std::pow(2.f, (note - 69) / 12.f);
    // Glide from the most recent voice when a note follows directly.
    Voice* last = nullptr;
    for (auto& v : v_) if (v.active && (!last || v.age > last->age)) last = &v;
    Voice* slot = nullptr;
    for (auto& v : v_) if (!v.active) { slot = &v; break; }
    if (!slot) { slot = &v_[0]; for (auto& v : v_) if (v.age < slot->age) slot = &v; }
    const float startF = (last && glide_ > 0.01f) ? last->freq : f;
    *slot = Voice {};
    slot->active = slot->gate = true;
    slot->note = note;
    slot->freq = startF;
    slot->target = f;
    slot->vel = vel;
    slot->age = ++counter_;
}

void PreviewSynth::noteOff(int note)
{
    for (auto& v : v_) if (v.active && v.note == note) v.gate = false;
}

void PreviewSynth::pitchBend(int value14)
{
    bend_ = (std::clamp(value14, 0, 16383) - 8192) / 8192.f;
}

void PreviewSynth::allNotesOff()
{
    for (auto& v : v_) v.gate = false;
    bend_ = 0.f;
}

void PreviewSynth::render(float* left, float* right, int numSamples, float gain)
{
    const float sr = (float) sr_;
    const float atk = 1.f - std::exp(-1.f / (0.004f * sr));
    const float rel = 1.f - std::exp(-1.f / (0.12f * sr));
    const float glideCoef = 1.f - std::exp(-1.f / (std::max(0.001f, glide_ * 0.25f) * sr));
    const float bendCoef = 1.f - std::exp(-1.f / (0.004f * sr));
    for (int i = 0; i < numSamples; ++i) {
        bendSm_ += (bend_ - bendSm_) * bendCoef;
        const float bendMul = std::pow(2.f, bendSm_ * (float) bendRange_ / 12.f);
        float out = 0.f;
        for (auto& v : v_) {
            if (!v.active) continue;
            v.freq += (v.target - v.freq) * glideCoef;
            const float f = std::min(v.freq * bendMul, sr * 0.45f);
            const float dt = f / sr;
            v.phase += dt;
            if (v.phase >= 1.f) v.phase -= 1.f;
            float s = 0.f;
            switch (wave_) {
                case Saw: s = 2.f * v.phase - 1.f - polyBlep(v.phase, dt); break;
                case Square: {
                    s = v.phase < 0.5f ? 1.f : -1.f;
                    s += polyBlep(v.phase, dt);
                    float t2 = v.phase + 0.5f; if (t2 >= 1.f) t2 -= 1.f;
                    s -= polyBlep(t2, dt);
                    break;
                }
                case Triangle: s = 1.f - 4.f * std::abs(v.phase - 0.5f); break;
                default: s = std::sin(kTwoPi * v.phase); break;
            }
            v.amp += ((v.gate ? 1.f : 0.f) - v.amp) * (v.gate ? atk : rel);
            // two-pole low-pass; tone sets the cutoff relative to the note, velocity opens it a little
            const float cutoff = std::min(sr * 0.42f, f * (1.5f + 30.f * tone_ * tone_) * (0.7f + 0.3f * v.vel));
            const float g = 1.f - std::exp(-kTwoPi * cutoff / sr);
            v.lp1 += (s - v.lp1) * g;
            v.lp2 += (v.lp1 - v.lp2) * g;
            out += v.lp2 * v.amp * v.vel * 0.22f;
            if (!v.gate && v.amp < 1e-4f) v.active = false;
        }
        for (auto& d : d_) {
            if (!d.active) continue;
            const float t = d.t;
            noise_ = noise_ * 1664525u + 1013904223u;
            const float n = (float) ((noise_ >> 8) & 0xffff) / 32768.f - 1.f;
            float s = 0.f;
            switch (d.cls) {
                case 0: {   // kick
                    const float f = 48.f + 110.f * std::exp(-t / 0.03f);
                    d.phase += f / sr; if (d.phase >= 1.f) d.phase -= 1.f;
                    s = std::sin(kTwoPi * d.phase) * std::exp(-t / 0.25f) * 0.9f;
                    if (t > 0.8f) d.active = false;
                    break;
                }
                case 1: {   // snare
                    d.phase += 190.f / sr; if (d.phase >= 1.f) d.phase -= 1.f;
                    d.lp += (n - d.lp) * 0.5f;
                    s = (d.lp * 0.6f * std::exp(-t / 0.12f) + 0.4f * std::sin(kTwoPi * d.phase) * std::exp(-t / 0.05f));
                    if (t > 0.6f) d.active = false;
                    break;
                }
                case 2: {   // hat
                    const float hp = n - d.hp1; d.hp1 = n;
                    s = hp * 0.3f * std::exp(-t / 0.035f);
                    if (t > 0.3f) d.active = false;
                    break;
                }
                default: {  // perc: wood block
                    d.phase += 820.f / sr; if (d.phase >= 1.f) d.phase -= 1.f;
                    s = std::sin(kTwoPi * d.phase) * std::exp(-t / 0.04f) * 0.6f;
                    if (t > 0.3f) d.active = false;
                    break;
                }
            }
            out += s * d.vel * 0.6f;
            d.t += 1.f / sr;
        }
        out *= gain;
        left[i] += out;
        if (right) right[i] += out;
    }
}
