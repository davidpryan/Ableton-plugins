#include "PreviewSynth.h"
#include <algorithm>
#include <cmath>

namespace {
constexpr double kTwoPi = 6.283185307179586;
inline float softClip(float x) { return x / (1.f + std::fabs(x)); }
}

void PreviewSynth::prepare(double sampleRate) {
    sr = sampleRate > 1000.0 ? sampleRate : 44100.0;
    for (auto& v : voices) v = Voice();
    ageCounter = 0;
    static const int combLen[4] = { 1116, 1188, 1277, 1356 };
    static const int apLen[2] = { 556, 441 };
    const double k = sr / 44100.0;
    for (int ch = 0; ch < 2; ++ch) {
        for (int i = 0; i < 4; ++i) {
            auto& c = combs[(size_t) (ch * 4 + i)];
            c.buf.assign((size_t) std::lround((combLen[i] + ch * 23) * k) + 1, 0.f);
            c.idx = 0; c.store = 0.f;
        }
        for (int i = 0; i < 2; ++i) {
            auto& a = allpasses[(size_t) (ch * 2 + i)];
            a.buf.assign((size_t) std::lround((apLen[i] + ch * 23) * k) + 1, 0.f);
            a.idx = 0;
        }
    }
    scratchL.assign(16384, 0.f);
    scratchR.assign(16384, 0.f);
}

void PreviewSynth::setParams(int w, float a, float r, float cutoff, float sp, float vol) {
    wave = std::min(3, std::max(0, w));
    const float atk = 0.004f * std::pow(1000.f, std::min(1.f, std::max(0.f, a)));     // 4 ms .. 4 s
    const float rel = 0.05f * std::pow(160.f, std::min(1.f, std::max(0.f, r)));       // 50 ms .. 8 s
    atkCoef = 1.f - std::exp(-1.f / (std::max(0.0005f, atk / 3.f) * (float) sr));
    relCoef = std::exp(-1.f / (std::max(0.01f, rel / 4.6f) * (float) sr));
    const float hz = 180.f * std::pow(80.f, std::min(1.f, std::max(0.f, cutoff)));    // 180 Hz .. 14 kHz
    cutCoef = 1.f - std::exp(-(float) kTwoPi * std::min(hz, (float) sr * 0.45f) / (float) sr);
    space = std::min(1.f, std::max(0.f, sp));
    volume = std::min(1.f, std::max(0.f, vol));
}

void PreviewSynth::noteOn(int note, int velocity) {
    Voice* slot = nullptr;
    for (auto& v : voices) if (!v.active) { slot = &v; break; }
    if (slot == nullptr) {   // steal: quietest releasing voice, else oldest
        float best = 1e9f;
        for (auto& v : voices) if (!v.gate && v.env < best) { best = v.env; slot = &v; }
        if (slot == nullptr) { uint32_t oldest = 0xffffffffu; for (auto& v : voices) if (v.age < oldest) { oldest = v.age; slot = &v; } }
    }
    Voice& v = *slot;
    v = Voice();
    v.active = v.gate = v.attacking = true;
    v.note = note;
    v.vel = (float) velocity / 127.f;
    v.freq = 440.f * std::pow(2.f, ((float) note - 69.f) / 12.f);
    v.pan = 0.5f + 0.35f * std::sin((float) note * 2.399f);
    v.age = ++ageCounter;
    v.ph1 = (double) (note * 37 % 100) / 100.0;
    v.ph2 = v.ph1 * 0.5; v.ph3 = v.ph1 * 0.25;
}

void PreviewSynth::noteOff(int note) {
    for (auto& v : voices) if (v.active && v.gate && v.note == note) { v.gate = false; v.attacking = false; }
}

void PreviewSynth::allNotesOff() { for (auto& v : voices) if (v.active) { v.gate = false; v.attacking = false; } }

void PreviewSynth::renderVoices(float* l, float* r, int n) {
    for (auto& v : voices) {
        if (!v.active) continue;
        const double inc = (double) v.freq / sr;
        const float gl = std::cos(v.pan * 1.5707963f), gr = std::sin(v.pan * 1.5707963f);
        const float gain = 0.16f * v.vel * v.vel * 0.7f + 0.05f * v.vel;
        const double det1 = 1.0 + 0.0035, det2 = 1.0 - 0.0045;
        for (int i = 0; i < n; ++i) {
            float s;
            switch (wave) {
                case 0: s = (float) std::sin(kTwoPi * v.ph1) + 0.18f * (float) std::sin(kTwoPi * v.ph1 * 2.0); break;
                case 1: { const float t = (float) v.ph1; s = 4.f * std::fabs(t - 0.5f) - 1.f; s += 0.1f * (float) std::sin(kTwoPi * v.ph1 * 3.0); } break;
                case 2: s = 2.f * (float) v.ph1 - 1.f; break;
                default: s = 0.6f * (2.f * (float) v.ph1 - 1.f) + 0.5f * (2.f * (float) v.ph2 - 1.f) + 0.5f * (2.f * (float) v.ph3 - 1.f); break;
            }
            v.ph1 += inc; if (v.ph1 >= 1.0) v.ph1 -= 1.0;
            v.ph2 += inc * det1; if (v.ph2 >= 1.0) v.ph2 -= 1.0;
            v.ph3 += inc * det2; if (v.ph3 >= 1.0) v.ph3 -= 1.0;
            // two one-pole low-pass stages (12 dB/oct) for a soft tone
            v.lp1 += cutCoef * (s - v.lp1);
            v.lp2 += cutCoef * (v.lp1 - v.lp2);
            if (v.attacking) { v.env += atkCoef * (1.05f - v.env); if (v.env >= 1.f) { v.env = 1.f; v.attacking = false; } }
            else if (!v.gate) { v.env *= relCoef; if (v.env < 1e-4f) { v.active = false; break; } }
            const float o = v.lp2 * v.env * gain;
            l[i] += o * gl;
            r[i] += o * gr;
        }
    }
}

void PreviewSynth::renderReverb(float* l, float* r, int n) {
    if (space <= 0.001f) return;
    const float wet = space * 0.55f;
    for (int i = 0; i < n; ++i) {
        const float in = (l[i] + r[i]) * 0.5f * 0.35f;
        float outL = 0.f, outR = 0.f;
        for (int ch = 0; ch < 2; ++ch) {
            float acc = 0.f;
            for (int c = 0; c < 4; ++c) {
                auto& cb = combs[(size_t) (ch * 4 + c)];
                const float y = cb.buf[(size_t) cb.idx];
                cb.store = y * (1.f - damp) + cb.store * damp;
                cb.buf[(size_t) cb.idx] = in + cb.store * feedback;
                if (++cb.idx >= (int) cb.buf.size()) cb.idx = 0;
                acc += y;
            }
            for (int a = 0; a < 2; ++a) {
                auto& ap = allpasses[(size_t) (ch * 2 + a)];
                const float bufout = ap.buf[(size_t) ap.idx];
                const float y = -acc + bufout;
                ap.buf[(size_t) ap.idx] = acc + bufout * 0.5f;
                if (++ap.idx >= (int) ap.buf.size()) ap.idx = 0;
                acc = y;
            }
            (ch == 0 ? outL : outR) = acc;
        }
        l[i] = l[i] * (1.f - wet * 0.5f) + outL * wet;
        r[i] = r[i] * (1.f - wet * 0.5f) + outR * wet;
    }
}

void PreviewSynth::render(float* left, float* right, int numSamples) {
    int done = 0;
    while (done < numSamples) {   // chunked so oversized host blocks never need a bigger scratch buffer
        const int n = std::min((int) scratchL.size(), numSamples - done);
        float* sl = scratchL.data(); float* sr2 = scratchR.data();
        std::fill(sl, sl + n, 0.f); std::fill(sr2, sr2 + n, 0.f);
        renderVoices(sl, sr2, n);
        renderReverb(sl, sr2, n);
        for (int i = 0; i < n; ++i) {
            const float a = softClip(sl[i] * volume * 1.6f), b = softClip(sr2[i] * volume * 1.6f);
            left[done + i] += a;
            if (right != nullptr) right[done + i] += b; else left[done + i] += b;
        }
        done += n;
    }
}
