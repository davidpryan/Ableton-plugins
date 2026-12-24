#include "PreviewSynth.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr float kPi = 3.14159265358979f;
constexpr float kTwoPi = 6.28318530717959f;
constexpr int kChunk = 256;

inline float polyBlep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}
inline float flush(float x) { return std::fabs(x) < 1.0e-15f ? 0.f : x; }
inline float midiToHz(int n) { return 440.f * std::pow(2.f, ((float) n - 69.f) / 12.f); }
}

void PreviewSynth::prepare(double sampleRate) {
    sr_ = sampleRate > 1000.0 ? sampleRate : 44100.0;
    cutSm_ = cutoff_; resSm_ = res_; volSm_ = vol_;
    for (auto& v : v_) v = Voice();
    lastNote_ = -1;
}

void PreviewSynth::setParams(int wave, float cutoff01, float res01, float envAmt01, float decay01, float glide01, float vol01) {
    auto c01 = [](float x) { return std::isfinite(x) ? std::clamp(x, 0.f, 1.f) : 0.f; };
    wave_ = std::clamp(wave, 0, (int) NumWaves - 1);
    cutoff_ = c01(cutoff01); res_ = c01(res01); envAmt_ = c01(envAmt01);
    decay_ = c01(decay01); glide_ = c01(glide01); vol_ = c01(vol01);
}

void PreviewSynth::allNotesOff() {
    for (auto& v : v_) {
        v.gate = false;
        v.ampTarget = 0.f;
    }
    lastNote_ = -1;
}

void PreviewSynth::noteOn(int note, int velocity, bool slide) {
    note = std::clamp(note, 0, 127);
    const float vel = (float) std::clamp(velocity, 1, 127) / 127.f;
    const float freq = midiToHz(note);

    if (slide) {
        Voice* tgt = nullptr;
        for (auto& v : v_)
            if (v.active && v.gate && (tgt == nullptr || v.age > tgt->age)) tgt = &v;
        if (tgt == nullptr && lastNote_ >= 0)
            for (auto& v : v_)
                if (v.active && v.note == lastNote_ && v.amp > 0.02f && (tgt == nullptr || v.age > tgt->age)) tgt = &v;
        if (tgt != nullptr) {
            tgt->note = note;
            tgt->targetFreq = freq;
            tgt->gate = true;
            tgt->ampTarget = 0.25f + 0.75f * vel;
            tgt->vel = vel;
            tgt->age = ++counter_;
            lastNote_ = note;
            return;
        }
    }

    Voice* pick = nullptr;
    for (auto& v : v_) if (!v.active) { pick = &v; break; }
    if (pick == nullptr) {   // steal: oldest releasing voice, else oldest overall
        for (auto& v : v_)
            if (!v.gate && (pick == nullptr || v.age < pick->age)) pick = &v;
        if (pick == nullptr)
            for (auto& v : v_) if (pick == nullptr || v.age < pick->age) pick = &v;
    }
    Voice& v = *pick;
    const bool wasActive = v.active;
    v.active = true; v.gate = true;
    v.note = note; v.freq = freq; v.targetFreq = freq;
    v.phase = 0.f; v.subPhase = 0.f;
    if (!wasActive) { v.amp = 0.f; v.lp1 = 0.f; v.lp2 = 0.f; }
    v.ampTarget = 0.25f + 0.75f * vel;
    v.filtEnv = 1.f;
    v.vel = vel;
    v.age = ++counter_;
    lastNote_ = note;
}

void PreviewSynth::noteOff(int note) {
    for (auto& v : v_)
        if (v.active && v.gate && v.note == note) { v.gate = false; v.ampTarget = 0.f; }
}

void PreviewSynth::render(float* left, float* right, int numSamples) {
    if (left == nullptr || numSamples <= 0) return;
    const float sr = (float) sr_;
    const float attackCoef = 1.f - std::exp(-1.f / (0.0007f * sr));
    const float releaseCoef = 1.f - std::exp(-1.f / ((0.008f + 0.032f * decay_) * sr));   // time constant; ~70-360 ms to silence
    const float fenvCoef = std::exp(-1.f / ((0.03f + 0.45f * decay_) * sr));
    const float glideCoef = 1.f - std::exp(-1.f / ((0.005f + 0.245f * glide_) * 0.4f * sr));
    const float smoothCoef = 1.f - std::exp(-1.f / (0.008f * sr));
    const float cutRatio = 12000.f / 60.f;

    float mix[kChunk], cutHz[kChunk], volArr[kChunk];
    int done = 0;
    while (done < numSamples) {
        const int n = std::min(kChunk, numSamples - done);
        resSm_ += (res_ - resSm_) * 0.25f;
        for (int i = 0; i < n; ++i) {
            cutSm_ += (cutoff_ - cutSm_) * smoothCoef;
            volSm_ += (vol_ - volSm_) * smoothCoef;
            cutHz[i] = 60.f * std::pow(cutRatio, cutSm_);
            volArr[i] = volSm_;
            mix[i] = 0.f;
        }
        const float k = 2.f - 1.95f * resSm_;           // damping: 2 (none) .. 0.05 (near self-osc)
        const float resMakeup = 1.f + 0.6f * resSm_;

        for (auto& v : v_) {
            if (!v.active) continue;
            for (int i = 0; i < n; ++i) {
                const auto si = (size_t) i;
                v.freq += (v.targetFreq - v.freq) * glideCoef;
                const float dt = std::clamp(v.freq / sr, 0.0001f, 0.45f);
                // oscillator
                float o;
                switch (wave_) {
                    case Square: {
                        float t2 = v.phase + 0.5f; if (t2 >= 1.f) t2 -= 1.f;
                        o = (v.phase < 0.5f ? 1.f : -1.f) + polyBlep(v.phase, dt) - polyBlep(t2, dt);
                        break;
                    }
                    case Pulse: {
                        float t2 = v.phase + 0.75f; if (t2 >= 1.f) t2 -= 1.f;
                        o = (v.phase < 0.25f ? 1.f : -1.f) + polyBlep(v.phase, dt) - polyBlep(t2, dt);
                        break;
                    }
                    case Triangle:
                        o = 4.f * std::fabs(v.phase - 0.5f) - 1.f;
                        break;
                    default:
                        o = 2.f * v.phase - 1.f - polyBlep(v.phase, dt);
                        break;
                }
                const float sub = std::sin(kTwoPi * v.subPhase);
                v.phase += dt; if (v.phase >= 1.f) v.phase -= 1.f;
                v.subPhase += dt * 0.5f; if (v.subPhase >= 1.f) v.subPhase -= 1.f;
                const float x = o * 0.8f + sub * 0.3f;

                // envelopes
                v.amp += (v.ampTarget - v.amp) * (v.ampTarget > v.amp ? attackCoef : releaseCoef);
                v.filtEnv *= fenvCoef;

                // TPT state-variable low-pass
                float fc = cutHz[si] * std::exp2(envAmt_ * v.filtEnv * (0.5f + 0.5f * v.vel) * 5.f);
                fc = std::min(fc, std::min(18000.f, sr * 0.45f));
                const float g = std::tan(kPi * fc / sr);
                const float a1 = 1.f / (1.f + g * (g + k)), a2 = g * a1, a3 = g * a2;
                const float v3 = x - v.lp2;
                const float v1 = a1 * v.lp1 + a2 * v3;
                const float v2 = v.lp2 + a2 * v.lp1 + a3 * v3;
                v.lp1 = flush(2.f * v1 - v.lp1);
                v.lp2 = flush(2.f * v2 - v.lp2);
                if (!std::isfinite(v.lp1) || !std::isfinite(v.lp2)) { v.lp1 = v.lp2 = 0.f; continue; }
                mix[i] += v2 * resMakeup * v.amp * 0.3f;

                if (!v.gate && v.amp < 1.0e-4f) {
                    v.active = false; v.amp = 0.f; v.lp1 = v.lp2 = 0.f;
                    break;
                }
            }
        }
        for (int i = 0; i < n; ++i) {
            const float y = std::tanh(mix[i] * volArr[i] * 1.5f);
            left[done + i] += y;
            if (right != nullptr) right[done + i] += y;
        }
        done += n;
    }
}
