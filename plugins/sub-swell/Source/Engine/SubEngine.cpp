#include "SubEngine.h"
#include <algorithm>
#include <cmath>

namespace ss {
namespace {
constexpr double kPi = 3.14159265358979323846;
constexpr float kTwoPi = 6.28318530717958647692f;

inline float clampf(float v, float lo, float hi) { return v < lo ? lo : (v > hi ? hi : v); }
inline float smooth01(float x) { x = clampf(x, 0.f, 1.f); return x * x * (3.f - 2.f * x); }

// polyBLEP residual for a unit step at phase 0 (t = phase, dt = phase increment)
inline float blep(float t, float dt) {
    if (t < dt) { t /= dt; return t + t - t * t - 1.f; }
    if (t > 1.f - dt) { t = (t - 1.f) / dt; return t * t + t + t + 1.f; }
    return 0.f;
}
inline float logcosh(float x) {
    const float a = std::fabs(x);
    return a + std::log1p(std::exp(-2.f * a)) - 0.69314718f;
}
// drive waveshapers: value f(x) and antiderivative F(x) for first-order anti-aliasing (ADAA)
inline float fOf(int type, float x) {
    switch (type) {
        case Soft: return std::tanh(x);
        case Tube: return std::tanh(x + 0.3f) - 0.29131261f;
        case Fold: return std::sin(1.5707963f * x);
        default:   return clampf(x, -1.f, 1.f);
    }
}
inline float FOf(int type, float x) {
    switch (type) {
        case Soft: return logcosh(x);
        case Tube: return logcosh(x + 0.3f) - 0.29131261f * x;
        case Fold: return -std::cos(1.5707963f * x) / 1.5707963f;
        default:
            if (x < -1.f) return -x - 0.5f;
            if (x > 1.f) return x - 0.5f;
            return 0.5f * x * x;
    }
}
} // namespace

const char* waveName(int i) {
    static const char* n[] = { "Sine", "Triangle", "Saw", "Square", "Warm" };
    return n[std::clamp(i, 0, (int) kNumWaves - 1)];
}
const char* driveName(int i) {
    static const char* n[] = { "Soft", "Tube", "Fold", "Hard" };
    return n[std::clamp(i, 0, (int) kNumDrives - 1)];
}
const char* shapeName(int i) {
    static const char* n[] = { "Pump", "Linear", "Pluck", "Swell", "Gate", "S-Curve", "Custom" };
    return n[std::clamp(i, 0, (int) kNumShapes - 1)];
}

void shapePoints(int shape, float* pts) {
    for (int i = 0; i < kCurvePoints; ++i) {
        const float x = (float) i / (float) (kCurvePoints - 1);
        float y = 0.f;
        switch (shape) {
            case Pump:       y = std::pow(1.f - x, 2.f); break;
            case Linear:     y = 1.f - x; break;
            case Pluck:      y = std::pow(1.f - x, 4.f); break;
            case SwellShape: y = 1.f - x * x; break;
            case Gate:       y = 1.f - smooth01((x - 0.55f) / 0.45f); break;
            case SCurve:     y = 1.f - smooth01(x); break;
            default:         y = std::pow(1.f - x, 2.f); break;
        }
        pts[i] = y;
    }
    pts[kCurvePoints - 1] = 0.f;
}

void buildDuckTable(const float* in, float* table) {
    float p[kCurvePoints];
    for (int i = 0; i < kCurvePoints; ++i) p[i] = clampf(in[i], 0.f, 1.f);
    p[kCurvePoints - 1] = 0.f;
    const int segs = kCurvePoints - 1;
    for (int i = 0; i < kDuckTable; ++i) {
        const float pos = (float) i / (float) (kDuckTable - 1) * (float) segs;
        const int s = std::min((int) pos, segs - 1);
        const float t = pos - (float) s;
        const float p0 = p[std::max(s - 1, 0)], p1 = p[s], p2 = p[s + 1], p3 = p[std::min(s + 2, segs)];
        const float v = 0.5f * ((2.f * p1) + (-p0 + p2) * t + (2.f * p0 - 5.f * p1 + 4.f * p2 - p3) * t * t
                               + (-p0 + 3.f * p1 - 3.f * p2 + p3) * t * t * t);
        table[i] = clampf(v, 0.f, 1.f);
    }
    table[kDuckTable - 1] = 0.f;
}

//==============================================================================
void SubEngine::prepare(double sampleRate) {
    sr = sampleRate > 1000.0 ? sampleRate : 44100.0;
    // note lists are de-duplicated, so 128 entries is the worst case: never allocate in noteOn/noteOff
    held.reserve(128); heldVel.reserve(128); deferred.reserve(128); pendingScratch.reserve(128);
    if (!tableSet) {
        float pts[kCurvePoints];
        shapePoints(Pump, pts);
        buildDuckTable(pts, duckTable.data());
    }
    reset();
}

void SubEngine::reset() {
    held.clear(); heldVel.clear(); deferred.clear();
    pedal = false; gate = false; stage = Idle; env = 0.f; pitchT = 1e9f; punchAmt = 0.f;
    phase = 0.0; bend = 0.f; curNote = (float) targetNote; counter = 0;
    clickEnv = clickLp = 0.f; rng = 12345u;
    xPrev = 0.f; lpIc1 = lpIc2 = hpIc1 = hpIc2 = 0.f; dcX = dcY = 0.f;
    lpHzSm = P.toneHz; hpHzSm = P.hpHz;
    levelSm = std::pow(10.f, P.levelDb / 20.f);
    midiDuckT = 1e9; duckSm = 1.f; freePpq = 0.0; playing = false;
    seqFreePpq = 0.0; seqLastIdx = -1000000000LL; seqVoice = false; seqTiedNext = false; seqPlayStep.store(-1);
    duckPos.store(1.f); duckGainOut.store(1.f); level.store(0.f); currentNote.store(-1.f);
    scopeWrite.store(0);
    for (auto& s : scope) s.store(0.f);
    updateFilters();
}

void SubEngine::setDuckTable(const float* t) {
    std::copy(t, t + kDuckTable, duckTable.begin());
    tableSet = true;
}

void SubEngine::setTransport(bool isPlaying, double ppq, double tempo) {
    playing = isPlaying;
    transportPpq = ppq;
    bpm = tempo > 20.0 && tempo < 999.0 ? tempo : 120.0;
}

void SubEngine::setPitchBend(float v) { bend = clampf(v, -1.f, 1.f); }
void SubEngine::duckTrigger() { midiDuckT = 0.0; }

void SubEngine::noteOn(int note, float vel) {
    const bool overlapping = !held.empty();
    held.erase(std::remove(held.begin(), held.end(), note), held.end());
    deferred.erase(std::remove(deferred.begin(), deferred.end(), note), deferred.end());
    held.push_back(note);
    if (P.seqOn) return;   // the sequencer owns the voice; the key only sets the root
    targetNote = note;
    velocity = clampf(vel, 0.f, 1.f);
    gate = true;
    const bool glide = P.glideMode == GlideAlways || (P.glideMode == GlideLegato && overlapping);
    if (!glide || P.glideMs < 0.5f) curNote = (float) note;
    const bool keepEnv = P.legatoEnv && overlapping;
    if (!keepEnv) {
        if (P.phaseReset && env < 1e-3f) phase = 0.0;
        stage = Attack;
        pitchT = 0.f;
        clickEnv = 1.f;
    }
}

void SubEngine::noteOff(int note) {
    auto it = std::find(held.begin(), held.end(), note);
    if (it == held.end()) return;
    if (pedal) {
        if (std::find(deferred.begin(), deferred.end(), note) == deferred.end()) deferred.push_back(note);
        return;
    }
    held.erase(it);
    if (P.seqOn) {
        if (held.empty()) seqRelease();
        return;
    }
    if (!held.empty()) {
        targetNote = held.back();
    } else {
        gate = false;
        if (stage != Idle) stage = Release;
    }
}

void SubEngine::sustainPedal(bool down) {
    if (pedal == down) return;
    pedal = down;
    if (!down) {
        pendingScratch.assign(deferred.begin(), deferred.end());
        deferred.clear();
        for (int n : pendingScratch) noteOff(n);
    }
}

void SubEngine::seqRelease() {
    seqVoice = false; seqTiedNext = false;
    gate = false;
    if (stage != Idle) stage = Release;
    seqPlayStep.store(-1, std::memory_order_relaxed);
}

// One sequencer step boundary: play, slide into, or rest.
void SubEngine::seqTrigger(long long idx) {
    const int n = std::max(1, std::min(P.seqSteps, kSeqSteps));
    const int s = (int) (((idx % n) + n) % n);
    if (held.empty()) { seqRelease(); return; }
    const int root = held.back();
    // a slide step glides in from the last played note, even across rests, so that note is held until then
    auto nextOnIsSlide = [&] {
        for (int k = 1; k < n; ++k) {
            const int j = (s + k) % n;
            if ((P.seqOnMask >> j) & 1u) return ((P.seqSlideMask >> j) & 1u) != 0u;
        }
        return false;
    };
    if (!((P.seqOnMask >> s) & 1u)) {            // rest
        if (seqVoice && nextOnIsSlide()) { seqTiedNext = true; return; }
        seqRelease();
        return;
    }
    const int note = std::max(0, std::min(127, root + (int) P.seqNote[s]));
    const bool slide = ((P.seqSlideMask >> s) & 1u) && seqVoice && n > 1;
    const bool acc = (P.seqAccMask >> s) & 1u;
    seqTiedNext = nextOnIsSlide();
    targetNote = note;
    seqPlayStep.store(s, std::memory_order_relaxed);
    gate = true; seqVoice = true;
    if (slide) {                                 // glide into the new pitch, envelope keeps ringing
        if (acc) velocity = clampf(P.seqAccent, 0.f, 1.f);
        if (stage == Idle || stage == Release) { stage = Attack; pitchT = 0.f; clickEnv = 1.f; }
        return;
    }
    curNote = (float) note;
    velocity = clampf(acc ? P.seqAccent : P.seqNormal, 0.f, 1.f);
    if (P.phaseReset && env < 1e-3f) phase = 0.0;
    stage = Attack; pitchT = 0.f; clickEnv = 1.f;
}

void SubEngine::allNotesOff() {
    held.clear(); deferred.clear(); pedal = false; gate = false;
    seqVoice = false; seqTiedNext = false;
    if (stage != Idle) stage = Release;
}

void SubEngine::updateFilters() {
    const float fcL = clampf(lpHzSm, 20.f, 0.45f * (float) sr);
    const float fcH = clampf(hpHzSm, 5.f, 0.45f * (float) sr);
    lpG = std::tan((float) kPi * fcL / (float) sr); lpK = 1.2f;
    hpG = std::tan((float) kPi * fcH / (float) sr); hpK = 1.4142f;
}

float SubEngine::renderOsc(float ph) {
    switch (P.wave) {
        case Triangle: return 1.f - 4.f * std::fabs(std::fmod(ph + 0.25f, 1.f) - 0.5f);
        case Warm:     return std::tanh(1.6f * std::sin(kTwoPi * ph)) * 1.0722f;
        default:       return std::sin(kTwoPi * ph);
    }
}

float SubEngine::shape(float x) {
    const int t = P.driveType;
    const float dx = x - xPrev;
    float y;
    if (std::fabs(dx) > 1e-4f) y = (FOf(t, x) - FOf(t, xPrev)) / dx;
    else y = fOf(t, 0.5f * (x + xPrev));
    xPrev = x;
    return y;
}

float SubEngine::duckGainAt(double ppq, double, bool) {
    // pattern lookup: most recent active step within the duck length
    const double stepBeats = std::max(0.0625, (double) P.duckStepBeats);
    const double stepPos = ppq / stepBeats;
    const double idx = std::floor(stepPos);
    const int n = std::max(1, std::min(P.duckSteps, kMaxSteps));
    const double len = std::max(0.1, (double) P.duckLen);
    const int back = (int) std::ceil(len);
    for (int j = 0; j <= back; ++j) {
        const long long s = (long long) idx - j;
        const int pos = (int) (((s % n) + n) % n);
        if (!((P.duckMask >> pos) & 1u)) continue;
        const double x = (stepPos - (double) s) / len;
        if (x >= 0.0 && x < 1.0) { duckPos.store((float) x, std::memory_order_relaxed); return (float) x; }
    }
    return -1.f;
}

void SubEngine::process(float* out, int numSamples) {
    const float sr_f = (float) sr;
    const float invSr = 1.f / sr_f;
    const float atkSamples = std::max(1.f, P.attackMs * 0.001f * sr_f);
    const float decCoef = std::exp(-4.6f / std::max(1.f, P.decayMs * 0.001f * sr_f));
    const float relCoef = std::exp(-4.6f / std::max(1.f, P.releaseMs * 0.001f * sr_f));
    const float glideMsEff = P.seqOn ? P.seqSlideMs : P.glideMs;
    const float glideCoef = (glideMsEff < 0.5f) ? 1.f : 1.f - std::exp(-4.6f / (glideMsEff * 0.001f * sr_f));
    const bool gliding = P.seqOn || P.glideMode != GlideOff;
    const bool seqRuns = P.seqOn && (playing || P.seqPreview);
    const double seqStep = std::max(0.03125, (double) P.seqStepBeats);
    const double seqGateFrac = clampf(P.seqGate, 0.05f, 1.f);
    double seqPpq = playing ? transportPpq : seqFreePpq;
    if (!P.seqOn || (!playing && !P.seqPreview)) {
        if (seqVoice) seqRelease();
        seqLastIdx = -1000000000LL;
    }
    const float sus = clampf(P.sustain, 0.f, 1.f);
    const float vGain = (1.f - P.velLevel) + P.velLevel * velocity;
    const float punchBase = P.pitchAmt * ((1.f - P.velPunch) + P.velPunch * velocity);
    const float pitchTime = std::max(0.002f, P.pitchTimeMs * 0.001f);
    const float pitchK = 2.f + P.pitchCurve * 10.f;
    const float pitchNorm = 1.f / (1.f - std::exp(-pitchK));
    const float pitchEnd = std::exp(-pitchK);
    const float clickCoef = std::exp(-1.f / (0.004f * sr_f));
    const float clickCut = clampf(0.02f + 0.9f * P.clickTone * P.clickTone, 0.02f, 0.95f);
    const float baseTranspose = P.transpose + P.fine * 0.01f;
    const float g = 1.f + P.drive * P.drive * 30.f;
    const float gNorm = P.driveType == Fold ? 1.f : 1.f / std::max(0.05f, fOf(P.driveType, g));
    const bool useDrive = P.drive > 0.0005f;
    const float targetLevel = std::pow(10.f, P.levelDb / 20.f);
    const float smCoef = 1.f - std::exp(-1.f / (0.01f * sr_f));
    const float duckDownCoef = 1.f - std::exp(-1.f / (std::max(0.05f, P.duckAttackMs) * 0.001f * sr_f));
    const float duckUpCoef = 1.f - std::exp(-1.f / (0.0004f * sr_f));
    const double beatsPerSample = bpm / (60.0 * sr);
    const bool beatMode = P.duckTrig == DuckBeat;
    const bool midiMode = P.duckTrig == DuckMidi;
    const float harmAmt = P.harm;
    const float harmNorm = 1.f / (1.f + 0.7f * harmAmt);
    double ppq = playing ? transportPpq : freePpq;
    const bool clockRuns = playing || P.duckFreeRun;
    const double midiLen = std::max(0.1, (double) P.duckLen) * std::max(0.0625, (double) P.duckStepBeats);
    float peak = 0.f;
    int scopeW = scopeWrite.load(std::memory_order_relaxed);

    for (int i = 0; i < numSamples; ++i) {
        if (((counter++) & 15u) == 0u) updateFilters();
        lpHzSm += (clampf(P.toneHz, 20.f, 20000.f) - lpHzSm) * smCoef;
        hpHzSm += (clampf(P.hpHz, 5.f, 200.f) - hpHzSm) * smCoef;
        levelSm += (targetLevel - levelSm) * smCoef;

        // ---- glide sequencer ----
        if (seqRuns) {
            const double sp = seqPpq / seqStep;
            const long long idx = (long long) std::floor(sp);
            if (idx != seqLastIdx) { seqLastIdx = idx; seqTrigger(idx); }
            if (seqVoice && !seqTiedNext && (sp - (double) idx) >= seqGateFrac) seqRelease();
            seqPpq += beatsPerSample;
        }

        // ---- pitch ----
        curNote = gliding ? curNote + ((float) targetNote - curNote) * glideCoef : (float) targetNote;
        pitchT += invSr;
        float punch = 0.f;
        if (pitchT < pitchTime) {
            const float t = pitchT / pitchTime;
            punch = punchBase * (std::exp(-pitchK * t) - pitchEnd) * pitchNorm;
        }
        const float semis = curNote + baseTranspose + bend * P.bendRange + punch;
        const float freq = 440.f * std::exp2((semis - 69.f) / 12.f);
        const float dt = clampf(freq * invSr, 0.f, 0.45f);
        phase += (double) dt;
        phase -= std::floor(phase);
        const float ph = (float) phase;

        // ---- oscillator ----
        float osc;
        if (P.wave == Saw) osc = 2.f * ph - 1.f - 2.f * blep(ph, dt);
        else if (P.wave == Square) {
            osc = ph < 0.5f ? 1.f : -1.f;
            osc += 2.f * blep(ph, dt);
            float p2 = ph + 0.5f; if (p2 >= 1.f) p2 -= 1.f;
            osc -= 2.f * blep(p2, dt);
            osc *= 0.9f;
        } else osc = renderOsc(ph);
        if (harmAmt > 0.001f)
            osc = (osc + harmAmt * (0.45f * std::sin(2.f * kTwoPi * ph) + 0.25f * std::sin(3.f * kTwoPi * ph))) * harmNorm;

        // ---- amp envelope ----
        switch (stage) {
            case Attack:
                env += 1.f / atkSamples;
                if (env >= 1.f) { env = 1.f; stage = Decay; }
                break;
            case Decay:
                env = sus + (env - sus) * decCoef;
                if (sus > 0.f && env - sus < 1e-4f) { env = sus; stage = Sustain; }
                else if (sus <= 0.f && env < 1e-5f) { env = 0.f; stage = Idle; }
                break;
            case Sustain: env = sus; if (sus <= 0.f) { env = 0.f; stage = Idle; } break;
            case Release:
                env *= relCoef;
                if (env < 1e-5f) { env = 0.f; stage = Idle; }
                break;
            case Idle: env = 0.f; break;
        }

        // ---- click ----
        float click = 0.f;
        if (P.click > 0.001f && clickEnv > 1e-4f) {
            rng = rng * 1664525u + 1013904223u;
            const float n = (float) (int32_t) rng * (1.f / 2147483648.f);
            clickLp += (n - clickLp) * clickCut;
            click = (clickLp - 0.5f * clickNoise) * clickEnv * P.click * 1.5f;
            clickNoise = clickLp;
            clickEnv *= clickCoef;
        }

        float y = (osc * env + click * (stage == Idle ? 0.f : 1.f)) * vGain;

        // ---- drive ----
        if (useDrive) {
            const float wet = shape(y * g) * gNorm;
            y = y + (wet - y) * clampf(P.driveMix, 0.f, 1.f);
        } else xPrev = y;

        // ---- tone low-pass and subsonic high-pass ----
        {
            const float hh = (y - (hpK + hpG) * hpIc1 - hpIc2) / (1.f + hpG * (hpG + hpK));
            const float bb = hpG * hh + hpIc1; hpIc1 = hpG * hh + bb;
            const float ll = hpG * bb + hpIc2; hpIc2 = hpG * bb + ll;
            y = hh;
        }
        {
            const float hh = (y - (lpK + lpG) * lpIc1 - lpIc2) / (1.f + lpG * (lpG + lpK));
            const float bb = lpG * hh + lpIc1; lpIc1 = lpG * hh + bb;
            const float ll = lpG * bb + lpIc2; lpIc2 = lpG * bb + ll;
            y = ll;
        }
        y *= levelSm;

        // ---- ducker ----
        float duckTarget = 1.f;
        float posOut = 1.f;
        if (beatMode && clockRuns) {
            const float x = duckGainAt(ppq, bpm, true);
            if (x >= 0.f) {
                posOut = x;
                const float fi = x * (float) (kDuckTable - 1);
                const int i0 = std::min((int) fi, kDuckTable - 2);
                const float a = duckTable[(size_t) i0] + (duckTable[(size_t) i0 + 1] - duckTable[(size_t) i0]) * (fi - (float) i0);
                duckTarget = 1.f - clampf(P.duckDepth, 0.f, 1.f) * a;
            }
            ppq += beatsPerSample;
        } else if (midiMode) {
            if (midiDuckT < midiLen) {
                const float x = (float) (midiDuckT / midiLen);
                posOut = x;
                const float fi = x * (float) (kDuckTable - 1);
                const int i0 = std::min((int) fi, kDuckTable - 2);
                const float a = duckTable[(size_t) i0] + (duckTable[(size_t) i0 + 1] - duckTable[(size_t) i0]) * (fi - (float) i0);
                duckTarget = 1.f - clampf(P.duckDepth, 0.f, 1.f) * a;
            }
            midiDuckT += beatsPerSample;
        } else if (clockRuns) {
            ppq += beatsPerSample;
        }
        duckSm += (duckTarget - duckSm) * (duckTarget < duckSm ? duckDownCoef : duckUpCoef);
        y *= duckSm;
        duckPos.store(posOut, std::memory_order_relaxed);

        // ---- safety: transparent below 0.8, soft knee above, never beyond +-1 ----
        const float a = std::fabs(y);
        if (a > 0.8f) y = std::copysign(0.8f + 0.2f * std::tanh((a - 0.8f) / 0.2f), y);
        if (std::isnan(y)) y = 0.f;     // NaN guard
        out[i] = y;
        peak = std::max(peak, std::fabs(y));

        if (((counter) % 48u) == 0u) {
            scope[(size_t) scopeW].store(y, std::memory_order_relaxed);
            scopeW = (scopeW + 1) % kScope;
        }
    }
    if (seqRuns && !playing) seqFreePpq = seqPpq; else if (!playing) seqFreePpq = 0.0;
    if (playing) transportPpq = ppq;
    else if (P.duckFreeRun) freePpq = ppq;
    else freePpq = 0.0;
    scopeWrite.store(scopeW, std::memory_order_relaxed);
    duckGainOut.store(duckSm, std::memory_order_relaxed);
    const float prev = level.load(std::memory_order_relaxed);
    level.store(std::max(peak, prev * 0.85f), std::memory_order_relaxed);
    currentNote.store(isActive() ? curNote : -1.f, std::memory_order_relaxed);
}

} // namespace ss
