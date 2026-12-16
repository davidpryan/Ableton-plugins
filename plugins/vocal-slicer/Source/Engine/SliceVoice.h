#pragma once
// JUCE-free playback voice for Vocal Slicer.
//  - Formant lock ON : pitch-synchronous overlap-add (PSOLA). Grains are cut at pitch marks and re-spaced,
//    so pitch changes while formants and slice duration stay put. Formant shift reads grains at a different rate.
//  - Formant lock OFF: plain varispeed resampling (pitch, formants and duration move together).
#include "SliceModel.h"
#include <array>

namespace vs
{
struct VoiceParams
{
    bool formantLock = true;
    float formantRatio = 1.f;   // formant scale (2^(st/12)), PSOLA only
    bool reverse = false;
    bool oneShot = true;        // ignore note-off, play slice to its end
    bool mono = false;
    float attack = 0.002f, decay = 0.2f, sustain = 1.f, release = 0.05f;   // seconds / level
    float velAmount = 0.7f;
    float glideMs = 0.f;
};

class Adsr
{
public:
    void setSampleRate (double sr) { sampleRate = sr; }
    void set (float a, float d, float s, float r)
    {
        attackInc = 1.f / std::max (1.f, std::max (0.0005f, a) * (float) sampleRate);
        decayCoef = coefFor (d);
        sustainLevel = std::max (0.f, std::min (1.f, s));
        releaseCoef = coefFor (r);
    }
    void noteOn() { state = Attack; if (level < 0.f) level = 0.f; }
    void noteOff() { if (state != Idle) state = Release; }
    void fastRelease (float ms) { releaseCoef = coefFor (ms * 0.001f); if (state != Idle) state = Release; }
    bool isIdle() const { return state == Idle; }
    bool isReleasing() const { return state == Release; }
    void reset() { state = Idle; level = 0.f; }
    float next()
    {
        switch (state)
        {
            case Idle: return 0.f;
            case Attack: level += attackInc; if (level >= 1.f) { level = 1.f; state = Decay; } break;
            case Decay: level += (sustainLevel - level) * decayCoef; if (std::abs (level - sustainLevel) < 1e-4f) { level = sustainLevel; state = Sustain; } break;
            case Sustain: level = sustainLevel; break;
            case Release: level -= level * releaseCoef; if (level < 1e-4f) { level = 0.f; state = Idle; } break;
        }
        return level;
    }
private:
    float coefFor (float seconds) const { return 1.f - std::exp (-5.f / std::max (1.f, std::max (0.0005f, seconds) * (float) sampleRate)); }
    enum State { Idle, Attack, Decay, Sustain, Release } state = Idle;
    double sampleRate = 44100.0;
    float level = 0.f, attackInc = 0.01f, decayCoef = 0.001f, releaseCoef = 0.001f, sustainLevel = 1.f;
};

class SliceVoice
{
public:
    void prepare (double sr)
    {
        sampleRate = sr; adsr.setSampleRate (sr);
        if (! windowReady)
        {
            for (int i = 0; i <= kWin; ++i) window[(size_t) i] = 0.5f - 0.5f * std::cos (6.2831853f * (float) i / (float) kWin);
            windowReady = true;
        }
        kill();
    }

    bool isActive() const { return active; }
    bool isReleasing() const { return active && adsr.isReleasing(); }
    int note() const { return noteNumber; }
    int sliceIndex() const { return sliceIdx; }
    uint32_t age() const { return startedAt; }
    double position() const { return readPos; }
    bool isSustainHeld = false;

    void kill() { active = false; for (auto& g : grains) g.active = false; adsr.reset(); model.reset(); }

    void start (std::shared_ptr<const Model> m, int slice, int note, float velocity, float ratio, const VoiceParams& p, uint32_t stamp)
    {
        if (! m || ! m->audio || slice < 0 || slice >= (int) m->slices.size()) return;
        model = std::move (m);
        data = model->audio.get();
        sl = model->slices[(size_t) slice];
        sliceIdx = slice; noteNumber = note; startedAt = stamp; isSustainHeld = false;
        dir = p.reverse ? -1 : 1;
        readPos = dir > 0 ? sl.start : sl.end - 1;
        ratioCur = ratioTarget = std::max (0.05f, ratio);
        params = p;
        velGain = (1.f - p.velAmount) + p.velAmount * velocity;
        grainCountdown = 0; markValid = false; draining = false; oneShotHold = p.oneShot;
        for (auto& g : grains) g.active = false;
        adsr.set (p.attack, p.decay, p.sustain, p.release);
        adsr.noteOn();
        rate = data->sr / sampleRate;                      // source samples consumed per output sample at unity pitch
        fadeInSamples = std::max (1.f, sl.fadeInMs * 0.001f * (float) data->sr);
        fadeOutSamples = std::max (1.f, sl.fadeOutMs * 0.001f * (float) data->sr);
        rng = 0x9E3779B9u ^ (uint32_t) (stamp * 2654435761u);
        active = true;
    }

    void noteOff() { if (active && ! oneShotHold) adsr.noteOff(); }
    void fastRelease() { if (active) adsr.fastRelease (3.f); }
    void setTargetRatio (float r) { ratioTarget = std::max (0.05f, std::min (16.f, r)); }
    void setParams (const VoiceParams& p) { params = p; adsr.set (p.attack, p.decay, p.sustain, p.release); oneShotHold = p.oneShot; }
    // legato retarget (mono mode): glide to a new pitch without retriggering
    void retarget (int note, float ratio) { noteNumber = note; setTargetRatio (ratio); if (adsr.isReleasing()) adsr.noteOn(); }

    // Adds into L / R (R may alias nothing; both required).
    void render (float* L, float* R, int n)
    {
        if (! active) return;
        const float glideCoef = 1.f - std::exp (-1.f / std::max (1.f, (params.mono && params.glideMs > 0.5f ? params.glideMs : 4.f) * 0.001f * (float) sampleRate));
        for (int i = 0; i < n; ++i)
        {
            ratioCur += (ratioTarget - ratioCur) * glideCoef;
            const float env = adsr.next();
            float oL = 0.f, oR = 0.f;

            const bool wantGrains = params.formantLock && (std::abs (ratioCur - 1.f) > 5e-4f || std::abs (params.formantRatio - 1.f) > 5e-4f);
            if (! draining)
            {
                if (wantGrains || anyGrain())
                {
                    if (wantGrains)
                    {
                        if (grainCountdown <= 0.0) { spawnGrain(); }
                        grainCountdown -= 1.0;
                    }
                    readPos += dir * rate;
                }
                else
                {
                    // direct (transparent) path: varispeed read; equals 1.0 when pitch is untouched
                    const float g = fadeGain (readPos);
                    float a, b; readInterp (readPos, a, b);
                    oL = a * g; oR = b * g;
                    readPos += dir * rate * (params.formantLock ? 1.0 : (double) ratioCur);
                }
                if (dir > 0 ? readPos >= sl.end : readPos <= sl.start) { draining = true; if (adsr.isReleasing() == false) adsr.fastRelease (std::max (3.f, sl.fadeOutMs)); }
            }
            if (anyGrain()) mixGrains (oL, oR);

            const float gain = env * velGain;
            L[i] += oL * gain; R[i] += oR * gain;
            if ((adsr.isIdle() || (draining && ! anyGrain())) )
            {
                if (draining && ! anyGrain()) { active = false; model.reset(); data = nullptr; return; }
                if (adsr.isIdle()) { active = false; for (auto& g : grains) g.active = false; model.reset(); data = nullptr; return; }
            }
        }
    }

private:
    static constexpr int kWin = 1024, kGrains = 24;
    struct Grain { bool active = false; double centre = 0; int age = 0, len = 0; float step = 1.f, gain = 1.f; };

    bool anyGrain() const { for (auto& g : grains) if (g.active) return true; return false; }
    float rand01() { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) * (1.f / 16777216.f); }

    float fadeGain (double pos) const
    {
        const double a = dir > 0 ? pos - sl.start : sl.end - pos, b = dir > 0 ? sl.end - pos : pos - sl.start;
        const float g = (float) std::min (a / fadeInSamples, b / fadeOutSamples);
        return g < 0.f ? 0.f : (g > 1.f ? 1.f : g);
    }

    static float hermite (float xm1, float x0, float x1, float x2, float t)
    {
        const float c1 = 0.5f * (x1 - xm1), c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2, c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }

    float sampleAt (const float* x, int i) const { return (i < sl.start || i >= sl.end) ? 0.f : x[i]; }
    float interp (const float* x, double pos) const
    {
        const int i = (int) std::floor (pos); const float t = (float) (pos - i);
        return hermite (sampleAt (x, i - 1), sampleAt (x, i), sampleAt (x, i + 1), sampleAt (x, i + 2), t);
    }
    void readInterp (double pos, float& l, float& r) const
    {
        l = interp (data->chan (0), pos); r = data->numCh > 1 ? interp (data->chan (1), pos) : l;
    }

    int peakNear (double centre, float halfSpan) const
    {
        const int n = data->size(), lo = std::max (sl.start, (int) (centre - halfSpan)), hi = std::min (std::min (n, sl.end) - 1, (int) (centre + halfSpan));
        int best = (int) centre; float bv = -1.f;
        for (int i = lo; i <= hi; ++i) { const float v = std::abs (data->mono[(size_t) i]); if (v > bv) { bv = v; best = i; } }
        return best;
    }

    void spawnGrain()
    {
        float P = data->periodAt (readPos);
        const bool voiced = P > 0.f;
        double centre = readPos;
        if (voiced)
        {
            if (! markValid || std::abs (readPos - mark) > 3.0 * P) { mark = peakNear (readPos, 0.4f * P); markValid = true; }
            int guard = 0;
            while (dir * (readPos - mark) > 0.5 * P && guard++ < 16)
            {
                const double expected = mark + dir * (double) P;
                mark = peakNear (expected, 0.3f * P);
            }
            centre = mark;
        }
        else { markValid = false; P = (float) (0.008 * data->sr); }

        const int len = std::max (32, (int) (2.0 * P / rate));
        Grain* slot = nullptr;
        for (auto& g : grains) if (! g.active) { slot = &g; break; }
        float hop = (float) (P / ratioCur / rate);
        if (! voiced) hop *= 0.8f + 0.4f * rand01();           // de-correlate noisy material
        if (slot != nullptr)
        {
            slot->active = true; slot->centre = centre; slot->age = 0; slot->len = len;
            slot->step = params.formantRatio * (float) rate;
            slot->gain = fadeGain (readPos) * std::min (1.f, 1.f / ratioCur);
        }
        grainCountdown += std::max (8.f, hop);
    }

    void mixGrains (float& oL, float& oR)
    {
        for (auto& g : grains)
        {
            if (! g.active) continue;
            const float wpos = (float) g.age / (float) g.len * (float) kWin;
            const int wi = (int) wpos; const float wf = wpos - (float) wi;
            const float w = window[(size_t) wi] + (window[(size_t) std::min (kWin, wi + 1)] - window[(size_t) wi]) * wf;
            const double src = g.centre + dir * ((double) g.age - 0.5 * g.len) * g.step;
            float a, b; readInterp (src, a, b);
            oL += a * w * g.gain; oR += b * w * g.gain;
            if (++g.age >= g.len) g.active = false;
        }
    }

    double sampleRate = 44100.0;
    bool active = false, draining = false, oneShotHold = true, markValid = false;
    std::shared_ptr<const Model> model;
    const SampleData* data = nullptr;
    Slice sl;
    int sliceIdx = -1, noteNumber = -1, dir = 1;
    uint32_t startedAt = 0, rng = 1;
    double readPos = 0, mark = 0, grainCountdown = 0, rate = 1.0;
    float ratioCur = 1.f, ratioTarget = 1.f, velGain = 1.f, fadeInSamples = 1.f, fadeOutSamples = 1.f;
    VoiceParams params;
    Adsr adsr;
    std::array<Grain, kGrains> grains;
    static inline std::array<float, kWin + 1> window {};
    static inline bool windowReady = false;
};
} // namespace vs
