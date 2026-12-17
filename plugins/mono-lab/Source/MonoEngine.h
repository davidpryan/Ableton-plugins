#pragma once
// Mono Lab engine: JUCE-free, header-only, allocation-free after prepare().
//
//   oscillator (polyBLEP saw/pulse blend, sub, noise) -> input drive -> ladder filter -> VCA -> drive
//   all at 2x, then an IIR half-band down to the host rate, DC blocker, ping-pong delay, volume.
//
// The filter is a 4-state analog model (Moog-style transistor ladder or a 303-style diode ladder),
// discretised with the trapezoidal rule and solved implicitly every sample, feedback included, so
// it stays stable and in tune right up to self-oscillation. Each stage has a soft limiter that
// bounds the self-oscillation level and gives the ladder its round overdrive.
#include "Params.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <complex>
#include <cstdint>
#include <cstdlib>
#include <string>
#include <vector>

namespace ml
{
constexpr double kPi = 3.14159265358979323846;

// ------------------------------------------------------------------------------------------------
// Pattern: 16 steps, each a note offset (-12..+24 semitones from the root), gate, accent and slide.
constexpr int kMaxSteps = 16;
struct Step { int note = 0; bool gate = true, accent = false, slide = false; };
using Pattern = std::array<Step, kMaxSteps>;

inline uint32_t packStep (const Step& s)
{
    return ((uint32_t) (std::clamp (s.note, -12, 24) + 12) & 63u) | (s.gate ? 64u : 0u) | (s.accent ? 128u : 0u) | (s.slide ? 256u : 0u);
}
inline Step unpackStep (uint32_t v)
{
    Step s; s.note = (int) (v & 63u) - 12; s.gate = (v & 64u) != 0; s.accent = (v & 128u) != 0; s.slide = (v & 256u) != 0;
    s.note = std::clamp (s.note, -12, 24);
    return s;
}

// Text form, one token per step: the note offset, then 'a' (accent), 's' (slide), 'r' (rest).
// e.g. "0a 0 12s 0 r 3 ..." Missing steps are rests.
inline std::string patternToString (const Pattern& p)
{
    std::string out;
    for (int i = 0; i < kMaxSteps; ++i)
    {
        if (i) out += ' ';
        out += std::to_string (p[(size_t) i].note);
        if (p[(size_t) i].accent) out += 'a';
        if (p[(size_t) i].slide) out += 's';
        if (! p[(size_t) i].gate) out += 'r';
    }
    return out;
}
inline Pattern parsePattern (const char* text)
{
    Pattern p;
    for (auto& s : p) { s = Step(); s.gate = false; }
    int i = 0;
    const char* c = text != nullptr ? text : "";
    while (*c != 0 && i < kMaxSteps)
    {
        while (*c == ' ' || *c == ',' || *c == '\t' || *c == '\n') ++c;
        if (*c == 0) break;
        Step s;
        char* end = nullptr;
        const long n = std::strtol (c, &end, 10);
        if (end == c) { ++c; continue; }   // skip garbage
        s.note = std::clamp ((int) n, -12, 24);
        c = end;
        while (*c == 'a' || *c == 's' || *c == 'r')
        {
            if (*c == 'a') s.accent = true; else if (*c == 's') s.slide = true; else s.gate = false;
            ++c;
        }
        p[(size_t) i++] = s;
    }
    return p;
}

inline const char* defaultPatternText() { return "0a 0 12s 0 r 0 10 0a 3s 3 0 12a r 7 0s 12"; }

// ------------------------------------------------------------------------------------------------
// 2x polyphase IIR half-band (two allpass chains; coefficients by de Soras' elliptic design).
// Same design as Console Strip's: zero latency, a little phase shift near the top of the band.
inline void halfbandCoefs (double* coef, int n, double transition)
{
    double k = std::tan ((1 - transition * 2) * kPi / 4); k *= k;
    const double kk = std::pow (1 - k * k, 0.25);
    const double e = 0.5 * (1 - kk) / (1 + kk), e4 = e * e * e * e;
    const double q = e * (1 + e4 * (2 + e4 * (15 + 150 * e4)));
    const int order = n * 2 + 1;
    for (int idx = 0; idx < n; ++idx)
    {
        const int c = idx + 1;
        double acc = 0, t = 0, j = 1; int i = 0;
        do { t = std::pow (q, i * (i + 1)) * std::sin ((i * 2 + 1) * c * kPi / order) * j; acc += t; j = -j; ++i; }
        while (std::fabs (t) > 1e-100 && i < 64);
        const double num = acc * std::pow (q, 0.25);
        acc = 0; j = -1; i = 1;
        do { t = std::pow (q, i * i) * std::cos (i * 2 * c * kPi / order) * j; acc += t; j = -j; ++i; }
        while (std::fabs (t) > 1e-100 && i < 64);
        const double den = acc + 0.5;
        const double ww = num / den, w2 = ww * ww;
        const double x = std::sqrt ((1 - w2 * k) * (1 - w2 / k)) / (1 + w2);
        coef[idx] = (1 - x) / (1 + x);
    }
}

class Halfband
{
public:
    static constexpr int N = 8;
    void setup (double transition) { halfbandCoefs (c, N, transition); reset(); }
    void reset() { for (int i = 0; i < N; ++i) dx[i] = dy[i] = 0; }
    inline float down (float i0, float i1)
    {
        double a = i1, b = i0;
        for (int i = 0; i < N; i += 2)
        {
            const double ta = dx[i], tb = dx[i + 1];
            dx[i] = a; dx[i + 1] = b;
            a = ta + (a - dy[i]) * c[i];
            b = tb + (b - dy[i + 1]) * c[i + 1];
            dy[i] = a; dy[i + 1] = b;
        }
        return (float) (0.5 * (a + b));
    }
private:
    double c[N] {}, dx[N] {}, dy[N] {};
};

// ------------------------------------------------------------------------------------------------
// Filter models. Each is a normalised open-loop state matrix A (input enters state 0) whose last
// state feeds back with gain k. w180 is the normalised frequency where the open loop's phase is
// -180 degrees (where the resonant peak sits and the filter self-oscillates); kOsc = 1/|H(j w180)|.
enum Model { Ladder24 = 0, Ladder12 = 1, DiodeAcid = 2 };

struct FilterModel
{
    double A[4][4] {};
    int tap = 3;                // output state (3 = 4-pole, 1 = 2-pole tap)
    double w180 = 1, kOsc = 4;
};

namespace detail
{
using cd = std::complex<double>;

// y = (sI - A)^-1 e0, returns state vector
inline void openLoopStates (const double (&A)[4][4], cd s, cd (&y)[4])
{
    cd M[4][5];
    for (int r = 0; r < 4; ++r)
    {
        for (int c = 0; c < 4; ++c) M[r][c] = (r == c ? s : cd (0)) - A[r][c];
        M[r][4] = r == 0 ? 1.0 : 0.0;
    }
    for (int c = 0; c < 4; ++c)
    {
        int piv = c;
        for (int r = c + 1; r < 4; ++r) if (std::abs (M[r][c]) > std::abs (M[piv][c])) piv = r;
        if (piv != c) for (int k = 0; k < 5; ++k) std::swap (M[c][k], M[piv][k]);
        for (int r = c + 1; r < 4; ++r)
        {
            const cd f = M[r][c] / M[c][c];
            for (int k = c; k < 5; ++k) M[r][k] -= f * M[c][k];
        }
    }
    for (int r = 3; r >= 0; --r)
    {
        cd acc = M[r][4];
        for (int k = r + 1; k < 4; ++k) acc -= M[r][k] * y[k];
        y[r] = acc / M[r][r];
    }
}

inline FilterModel makeModel (int m)
{
    FilterModel f;
    auto& A = f.A;
    if (m == DiodeAcid)
    {   // diode ladder: each capacitor is coupled to both neighbours (tridiagonal), so the poles
        // spread out: a softer slope and a rounder, more "rubbery" resonance than the transistor ladder.
        const double D[4][4] = { { -2, 1, 0, 0 }, { 1, -2, 1, 0 }, { 0, 1, -2, 1 }, { 0, 0, 1, -1 } };
        for (int r = 0; r < 4; ++r) for (int c = 0; c < 4; ++c) A[r][c] = D[r][c];
        f.tap = 3;
    }
    else
    {   // transistor ladder: four buffered one-pole stages
        const double L[4][4] = { { -1, 0, 0, 0 }, { 1, -1, 0, 0 }, { 0, 1, -1, 0 }, { 0, 0, 1, -1 } };
        for (int r = 0; r < 4; ++r) for (int c = 0; c < 4; ++c) A[r][c] = L[r][c];
        f.tap = m == Ladder12 ? 1 : 3;
    }
    // find the -180 degree point of the 4th state's response by scanning the unwrapped phase
    auto phaseAt = [&A] (double w) { cd y[4]; openLoopStates (A, cd (0, w), y); return std::arg (y[3]); };
    double prevW = 1e-3, prevP = phaseAt (prevW), unwrap = 0, lo = 0, hi = 0;
    bool found = false;
    for (int i = 1; i <= 4000 && ! found; ++i)
    {
        const double w = 1e-3 * std::pow (1e6, i / 4000.0);
        double p = phaseAt (w);
        while (p + unwrap - prevP > kPi) unwrap -= 2 * kPi;
        while (p + unwrap - prevP < -kPi) unwrap += 2 * kPi;
        p += unwrap;
        if (p <= -kPi) { lo = prevW; hi = w; found = true; }
        prevW = w; prevP = p;
    }
    if (found)
    {
        // phase is monotonic here; bisect on the (wrapped) sign of the imaginary part of H
        for (int it = 0; it < 80; ++it)
        {
            const double mid = std::sqrt (lo * hi);
            cd y[4]; openLoopStates (A, cd (0, mid), y);
            // near -180 degrees: imag(H) goes from negative (phase > -180) to positive (phase < -180)
            if (y[3].imag() < 0) lo = mid; else hi = mid;
        }
        f.w180 = std::sqrt (lo * hi);
        cd y[4]; openLoopStates (A, cd (0, f.w180), y);
        f.kOsc = 1.0 / std::abs (y[3]);
    }
    return f;
}
} // namespace detail

inline const FilterModel& filterModel (int m)
{
    static const std::array<FilterModel, 3> models = { detail::makeModel (0), detail::makeModel (1), detail::makeModel (2) };
    return models[(size_t) std::clamp (m, 0, 2)];
}

inline double resoToK (int model, double reso) { return filterModel (model).kOsc * 1.04 * std::clamp (reso, 0.0, 1.0); }
// partial make-up for the ladder's passband loss as resonance rises (1/(1+k) at DC)
inline double resoMakeup (double k) { return std::pow (1.0 + k, 0.6); }

// Analog response of the filter (used by the editor's curve and by the tests).
inline double filterResponseDb (int model, double cutoff, double reso, double f)
{
    const auto& m = filterModel (model);
    detail::cd y[4];
    detail::openLoopStates (m.A, detail::cd (0, m.w180 * f / std::max (1.0, cutoff)), y);
    const double k = resoToK (model, reso);
    const auto h = y[m.tap] / (1.0 + k * y[3]) * resoMakeup (k);
    return 20.0 * std::log10 (std::max (1e-9, std::abs (h)));
}

inline float tanhA (float x)
{   // rational tanh, exact at 0 and saturating at +-1
    x = std::clamp (x, -3.f, 3.f);
    return x * (27.f + x * x) / (27.f + 9.f * x * x);
}

class Ladder
{
public:
    void reset() { for (auto& v : y) v = 0; xPrev = 0; }
    void setModel (int m) { model = std::clamp (m, 0, 2); }

    // G = tan(pi f / fs) / w180 (prewarped so the resonant peak lands exactly on f); k = feedback.
    inline double process (double x, double G, double k)
    {
        const auto& fm = filterModel (model);
        double P[4][5];
        for (int r = 0; r < 4; ++r)
        {
            double rhs = 0;
            for (int c = 0; c < 4; ++c)
            {
                double Mrc = fm.A[r][c];
                if (r == 0 && c == 3) Mrc -= k;
                P[r][c] = (r == c ? 1.0 : 0.0) - G * Mrc;
                rhs += ((r == c ? 1.0 : 0.0) + G * Mrc) * y[c];
            }
            if (r == 0) rhs += G * (x + xPrev);
            P[r][4] = rhs;
        }
        for (int c = 0; c < 4; ++c)
        {
            int piv = c;
            for (int r = c + 1; r < 4; ++r) if (std::fabs (P[r][c]) > std::fabs (P[piv][c])) piv = r;
            if (piv != c) for (int q = 0; q < 5; ++q) std::swap (P[c][q], P[piv][q]);
            const double inv = 1.0 / P[c][c];
            for (int r = c + 1; r < 4; ++r)
            {
                const double f = P[r][c] * inv;
                for (int q = c; q < 5; ++q) P[r][q] -= f * P[c][q];
            }
        }
        double n[4];
        for (int r = 3; r >= 0; --r)
        {
            double acc = P[r][4];
            for (int q = r + 1; q < 4; ++q) acc -= P[r][q] * n[q];
            n[r] = acc / P[r][r];
        }
        for (int r = 0; r < 4; ++r) y[r] = limit (n[r]);
        xPrev = x;
        return y[fm.tap];
    }
    double state (int i) const { return y[i]; }

private:
    static inline double limit (double v)
    {   // transparent below ~0.6, soft ceiling near 1.4
        constexpr double L4 = 1.0 / (1.4 * 1.4 * 1.4 * 1.4);
        const double v2 = v * v;
        return v / std::sqrt (std::sqrt (1.0 + v2 * v2 * L4));
    }
    int model = DiodeAcid;
    double y[4] {}, xPrev = 0;
};

// ------------------------------------------------------------------------------------------------
class Env
{
public:
    enum Stage { Idle, Attack, Decay, Release };
    void reset() { stage = Idle; v = 0; }
    void trigger() { stage = Attack; }           // attacks from the current level: no click
    void release() { if (stage != Idle) stage = Release; }
    // attackInc per sample, decay/release one-pole coefficients
    inline float tick (float attackInc, float decayCoef, float sustain, float releaseCoef)
    {
        switch (stage)
        {
            case Attack:  v += attackInc; if (v >= 1.f) { v = 1.f; stage = Decay; } break;
            case Decay:   v += (sustain - v) * decayCoef; break;
            case Release: v -= v * releaseCoef; if (v < 1e-5f) { v = 0; stage = Idle; } break;
            case Idle: default: break;
        }
        return v;
    }
    float value() const { return v; }
    Stage getStage() const { return stage; }
private:
    Stage stage = Idle;
    float v = 0;
};

struct Transport { bool playing = false; double ppq = 0; double bpm = 120; };

inline double seqRateBeats (int r) { static const double b[] = { 0.5, 0.25, 1.0 / 6.0, 0.125 }; return b[std::clamp (r, 0, 3)]; }
inline double lfoSyncBeats (int s) { static const double b[] = { 0, 4, 2, 1, 0.5, 0.25, 2.0 / 3, 1.0 / 3, 1.0 / 6, 1.5, 0.75 }; return b[std::clamp (s, 0, 10)]; }
inline double delayBeats (int t) { static const double b[] = { 0.25, 0.5, 0.75, 1, 1.5, 2 }; return b[std::clamp (t, 0, 5)]; }

// ------------------------------------------------------------------------------------------------
class Synth
{
public:
    Synth()
    {
        const auto p = parsePattern (defaultPatternText());
        for (int i = 0; i < kMaxSteps; ++i) pattern[(size_t) i].store (packStep (p[(size_t) i]));
    }

    // Lock-free pattern store (the editor writes, the audio thread reads at each step).
    std::array<std::atomic<uint32_t>, kMaxSteps> pattern;
    void setPattern (const Pattern& p) { for (int i = 0; i < kMaxSteps; ++i) pattern[(size_t) i].store (packStep (p[(size_t) i])); }
    Pattern getPattern() const { Pattern p; for (int i = 0; i < kMaxSteps; ++i) p[(size_t) i] = unpackStep (pattern[(size_t) i].load()); return p; }

    std::atomic<int> currentStep { -1 };
    std::atomic<float> outPeak { 0.f }, cutoffNow { 0.f };
    int noteStarts = 0;     // count of voice note starts (tests)

    void prepare (double sampleRate)
    {
        sr = sampleRate > 0 ? sampleRate : 44100.0;
        fsO = sr * 2.0;
        hb.setup (0.04);
        dlyLen = (int) (sr * 2.6) + 4;
        dlyL.assign ((size_t) dlyLen, 0.f);
        dlyR.assign ((size_t) dlyLen, 0.f);
        reset();
    }

    void reset()
    {
        hb.reset(); lad.reset(); fenv.reset(); aenv.reset();
        phase = subPhase = 0; held = 0; gateOpen = false; hasPlayed = false;
        pitch = target = 60; accentCap = 0; accentSm = 0; dcX = dcY = 0;
        std::fill (dlyL.begin(), dlyL.end(), 0.f); std::fill (dlyR.begin(), dlyR.end(), 0.f);
        dlyW = 0; dlySm = -1; dlyWet = 0; lpL = lpR = hpL = hpR = 0;
        seqWasActive = false; lastStepNum = INT64_MIN; gateOffAt = -1; prevSlide = false; seqClock = 0;
        currentStep.store (-1); lfoPhase = 0; lfoHeld = 0; lfoSm = 0;
        cutSm = -1; volSm = -1; resoSm = -1;
        bend = 0; wheel = 0; noteStarts = 0;
    }

    void setParams (const Params& p)
    {
        if (p.seqMode != P.seqMode && gateOpen) voiceStop();     // switching modes never leaves a hung note
        if (p.seqMode != P.seqMode) { seqWasActive = false; currentStep.store (-1); }
        P = p;
        lad.setModel (p.model);
    }
    const Params& params() const { return P; }

    void beginBlock (const Transport& t)
    {
        tr = t;
        if (! (tr.bpm > 1.0 && tr.bpm < 1000.0)) tr.bpm = 120.0;
        blockPos = 0;
    }

    // ---- MIDI ----
    void noteOn (int note, float vel)
    {
        const bool overlapping = held > 0 && gateOpen;
        removeHeld (note);
        if (held < kHeld) heldNotes[held++] = note; else { std::copy (heldNotes + 1, heldNotes + kHeld, heldNotes); heldNotes[kHeld - 1] = note; }
        lastVel = vel;
        if (P.seqMode != 0) return;       // the sequencer reads the held keys
        const bool glide = P.glideMs > 0.5f && (P.glideMode == 1 || overlapping);
        const bool legato = overlapping && P.trigMode == 1;
        voiceStart (note, vel, vel >= 0.79f, legato, glide, false);
    }
    void noteOff (int note)
    {
        const bool wasTop = held > 0 && heldNotes[held - 1] == note;
        removeHeld (note);
        if (P.seqMode != 0) return;
        if (! wasTop) return;
        if (held > 0) voiceStart (heldNotes[held - 1], lastVel, false, P.trigMode == 1, P.glideMs > 0.5f, false);
        else voiceStop();
    }
    void allNotesOff() { held = 0; voiceStop(); }
    void pitchBend (float v) { bend = std::clamp (v, -1.f, 1.f) * 2.f; }
    void modWheel (float v) { wheel = std::clamp (v, 0.f, 1.f); }

    float getPitch() const { return (float) pitch; }
    bool isGateOpen() const { return gateOpen; }
    float ampEnv() const { return aenv.value(); }

    // ---- audio ----
    void process (float* L, float* R, int n)
    {
        if (n <= 0) return;
        // per-segment coefficients
        const float aInc = (float) (1.0 / std::max (1.0, P.aAttackMs * 0.001 * fsO));
        const float fInc = (float) (1.0 / std::max (1.0, P.fAttackMs * 0.001 * fsO));
        auto coef = [this] (double ms, double div) { return (float) (1.0 - std::exp (-div / std::max (1.0, ms * 0.001 * fsO))); };
        const float aDec = coef (P.aDecayMs, 4.0), aRel = coef (P.aReleaseMs, 5.0);
        // accented notes get a short fixed filter decay, like the 303's accent circuit
        const float fDecNorm = coef (P.decayMs, 4.0), fDecAcc = coef (std::min (P.decayMs, 200.f), 4.0);
        const float fRel = coef (P.fReleaseMs, 5.0);
        const float accCoef = coef (45.0, 1.0);
        const float smB = (float) (1.0 - std::exp (-1.0 / (0.004 * sr)));      // 4 ms parameter smoothing (base rate)
        const double kTarget = resoToK (P.model, P.reso);
        const double lnCut = std::log (std::max (20.f, P.cutoff));
        const float volTarget = std::pow (10.f, P.volumeDb / 20.f);
        if (cutSm < 0) { cutSm = (float) lnCut; resoSm = (float) kTarget; volSm = volTarget; }
        const float inGain = 0.6f + P.fDrive * P.fDrive * 5.f;
        const float inMakeup = 1.f / std::sqrt (inGain);
        const float driveG = 1.f + 30.f * P.drive * P.drive;
        const float driveMix = std::min (1.f, P.drive * 6.f);
        const float driveOut = 1.f / (0.55f + 0.45f * std::sqrt (driveG));
        const float noiseAmt = P.noise * 0.8f, subAmt = P.sub;
        const float maxF = (float) (0.42 * fsO);
        const float bpb = (float) (tr.bpm / 60.0 / sr);     // beats per base sample
        const double tuneSemis = P.tune + P.fine * 0.01;
        const float lfoPitchDepth = 12.f * P.lfoPitch * P.lfoPitch + wheel * 0.6f;

        // delay
        const double dTarget = std::clamp (delayBeats (P.dlyTime) * 60.0 / tr.bpm * sr, 1.0, (double) dlyLen - 4.0);
        if (dlySm < 0) dlySm = dTarget;
        const float toneCo = (float) (1.0 - std::exp (-2.0 * kPi * P.dlyTone / sr));
        const float hpCo = (float) (1.0 - std::exp (-2.0 * kPi * 120.0 / sr));
        const float wetTarget = P.dlyOn ? P.dlyMix : 0.f;
        const float dcCo = (float) (1.0 - 2.0 * kPi * 8.0 / sr);
        float peak = 0;

        for (int i = 0; i < n; ++i)
        {
            const double beat = tr.ppq + (double) (blockPos + i) * bpb;
            seqTick (beat, bpb);

            // LFO (base rate)
            float lfo = 0;
            {
                const double syncB = lfoSyncBeats (P.lfoSync);
                double ph;
                if (syncB > 0 && tr.playing) { ph = beat / syncB; ph -= std::floor (ph); }
                else
                {
                    const double hz = syncB > 0 ? tr.bpm / 60.0 / syncB : P.lfoRate;
                    lfoPhase += hz / sr; lfoPhase -= std::floor (lfoPhase); ph = lfoPhase;
                }
                if (ph < lfoLast) lfoHeld = (float) (rnd() * 2.0 - 1.0);
                lfoLast = ph;
                float raw;
                switch (P.lfoShape)
                {
                    case 1: raw = (float) (1.0 - 4.0 * std::fabs (ph - 0.5)); break;
                    case 2: raw = (float) (1.0 - 2.0 * ph); break;
                    case 3: raw = ph < 0.5 ? 1.f : -1.f; break;
                    case 4: raw = lfoHeld; break;
                    default: raw = (float) std::sin (2.0 * kPi * ph); break;
                }
                lfoSm += (raw - lfoSm) * 0.08f;     // ~0.3 ms de-click for square and S&H
                lfo = lfoSm;
            }

            cutSm += ((float) lnCut - cutSm) * smB;
            resoSm += ((float) kTarget - resoSm) * smB;
            volSm += (volTarget - volSm) * smB;
            accentSm += ((curAccent ? P.accent : 0.f) - accentSm) * smB;
            const double k = resoSm;
            const double makeup = resoMakeup (k);
            const float pwNow = std::clamp (P.pw + lfo * 0.45f * P.lfoPw, 0.03f, 0.97f);
            const float pitchMod = (float) tuneSemis + bend + lfo * lfoPitchDepth;
            const float cutLfo = lfo * P.lfoCut * 3.f;

            float os[2];
            for (int s = 0; s < 2; ++s)
            {
                pitch += (target - pitch) * (glideOn ? glideCo : 1.f);
                const double f0 = 440.0 * std::exp2 ((pitch + pitchMod - 69.0) / 12.0);
                const double dt = std::min (0.45, f0 / fsO);
                // oscillator
                phase += dt; if (phase >= 1.0) phase -= 1.0;
                subPhase += dt * 0.5; if (subPhase >= 1.0) subPhase -= 1.0;
                const float saw = (float) (2.0 * phase - 1.0 - blep (phase, dt));
                double ph2 = phase - pwNow; if (ph2 < 0) ph2 += 1.0;
                const float pulse = (float) ((phase < pwNow ? 1.0 : -1.0) + blep (phase, dt) - blep (ph2, dt));
                double sp2 = subPhase + 0.5; if (sp2 >= 1.0) sp2 -= 1.0;
                const float sub = (float) ((subPhase < 0.5 ? 1.0 : -1.0) + blep (subPhase, dt * 0.5) - blep (sp2, dt * 0.5));
                float x = saw + (pulse - saw) * P.wave + sub * subAmt;
                if (noiseAmt > 0) x += (float) (rnd() * 2.0 - 1.0) * noiseAmt;
                x = tanhA (x * 0.5f * inGain) * inMakeup;

                // envelopes
                const float fe = fenv.tick (fInc, curAccent ? fDecAcc : fDecNorm, P.fSustain, fRel);
                const float ae = aenv.tick (aInc, aDec, P.aSustain, aRel);
                accentCap += (fe * accentSm - accentCap) * accCoef;

                const float oct = P.envMod * 4.5f * fe + accentCap * 3.f + P.keyTrack * (float) (pitch - 60.0) / 12.f + cutLfo;
                const float fc = std::clamp ((float) std::exp (cutSm) * std::exp2 (oct), 12.f, maxF);
                const double G = std::tan (kPi * fc / fsO) / filterModel (P.model).w180;
                float y = (float) (lad.process (x, G, k) * makeup);
                if (s == 1) cutoffNow.store (fc);

                // VCA
                y *= ae * (1.f + accentSm * 1.1f) * (0.65f + 0.35f * curVel);

                // drive
                if (driveMix > 0)
                {
                    const float v = y * driveG;
                    float d;
                    switch (P.driveType)
                    {
                        case 1: { const float c = std::clamp (v, -1.5f, 1.5f); d = c - c * c * c / 6.75f; break; }
                        case 2: { d = tanhA (v + 0.7f * std::fabs (v)) - 0.35f * tanhA (0.5f * v); break; }
                        default: d = tanhA (v + 0.2f) - 0.1974f; break;
                    }
                    y += (d * driveOut - y) * driveMix;
                }
                os[s] = y;
            }
            float out = hb.down (os[0], os[1]);
            // DC blocker (asymmetric drive and fuzz add offset)
            const float dc = out - dcX + dcCo * dcY; dcX = out; dcY = dc; out = dc;

            // ping-pong delay
            dlySm += (dTarget - dlySm) * 0.0005;
            dlyWet += (wetTarget - dlyWet) * smB;
            float l = out, r = out;
            if (dlyWet > 1e-4f || P.dlyOn)
            {
                const float dl = readDelay (dlyL, dlySm), dr = readDelay (dlyR, dlySm);
                const float sendIn = P.dlyOn ? out : 0.f;
                float fbl = dr * P.dlyFb, fbr = dl * P.dlyFb;
                lpL += (fbl - lpL) * toneCo; lpR += (fbr - lpR) * toneCo;
                hpL += (lpL - hpL) * hpCo; hpR += (lpR - hpR) * hpCo;
                dlyL[(size_t) dlyW] = tanhA (sendIn + (lpL - hpL));
                dlyR[(size_t) dlyW] = tanhA (lpR - hpR);
                if (++dlyW >= dlyLen) dlyW = 0;
                l += dl * dlyWet; r += dr * dlyWet;
            }
            l *= volSm; r *= volSm;
            L[i] = l;
            if (R != nullptr) R[i] = r;
            peak = std::max (peak, std::max (std::fabs (l), std::fabs (r)));
        }
        blockPos += n;
        outPeak.store (peak);
    }

private:
    static inline double blep (double t, double dt)
    {
        if (t < dt) { t /= dt; return t + t - t * t - 1.0; }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return t * t + t + t + 1.0; }
        return 0.0;
    }
    inline double rnd() { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return (double) (rng >> 11) * (1.0 / 9007199254740992.0); }

    inline float readDelay (const std::vector<float>& b, double d) const
    {
        double rp = (double) dlyW - d;
        while (rp < 0) rp += dlyLen;
        const int i0 = (int) rp; const float fr = (float) (rp - i0);
        const int i1 = i0 + 1 >= dlyLen ? 0 : i0 + 1;
        return b[(size_t) i0] + (b[(size_t) i1] - b[(size_t) i0]) * fr;
    }

    void removeHeld (int note)
    {
        int w = 0;
        for (int r = 0; r < held; ++r) if (heldNotes[r] != note) heldNotes[w++] = heldNotes[r];
        held = w;
    }

    void voiceStart (int note, float vel, bool accent, bool legato, bool glide, bool slide)
    {
        target = std::clamp (note, 0, 127);
        const float gms = slide ? (P.glideMs > 0.5f ? P.glideMs : 60.f) : P.glideMs;
        glideCo = (float) (1.0 - std::exp (-3.0 / std::max (1.0, gms * 0.001 * fsO)));   // ~95% of the way in the glide time
        glideOn = glide && hasPlayed;
        if (! glideOn) pitch = target;
        if (! legato || ! gateOpen) { fenv.trigger(); aenv.trigger(); }
        curAccent = accent; curVel = vel;
        gateOpen = true; hasPlayed = true;
        ++noteStarts;
    }
    void voiceStop()
    {
        gateOpen = false;
        fenv.release(); aenv.release();
    }

    // ---- step sequencer (base rate, sample accurate) ----
    void seqTick (double hostBeat, float bpb)
    {
        if (P.seqMode == 0) return;
        bool active; double pos;
        if (P.seqMode == 2) { active = tr.playing; pos = hostBeat; }
        else
        {
            active = held > 0;
            if (active && ! seqWasActive) seqClock = 0;
            pos = tr.playing ? hostBeat : seqClock;
            if (active) seqClock += bpb;
        }
        if (! active)
        {
            if (seqWasActive)
            {
                if (gateOpen) voiceStop();
                seqWasActive = false; lastStepNum = INT64_MIN; gateOffAt = -1; prevSlide = false;
                currentStep.store (-1);
            }
            return;
        }
        if (! seqWasActive) { seqWasActive = true; lastStepNum = INT64_MIN; prevSlide = false; gateOffAt = -1; }

        const double stepLen = seqRateBeats (P.seqRate), pairLen = stepLen * 2.0;
        const double secondStart = stepLen * (1.0 + std::clamp ((double) P.swing, 0.0, 0.5));
        const double pairIdx = std::floor (pos / pairLen);
        const double within = pos - pairIdx * pairLen;
        const bool second = within >= secondStart;
        const int64_t stepNum = (int64_t) pairIdx * 2 + (second ? 1 : 0);
        if (stepNum != lastStepNum)
        {
            lastStepNum = stepNum;
            const int len = std::clamp (P.seqLen, 1, kMaxSteps);
            const int idx = (int) (((stepNum % len) + len) % len);
            const double start = pairIdx * pairLen + (second ? secondStart : 0.0);
            const double dur = second ? pairLen - secondStart : secondStart;
            triggerStep (idx, start, dur);
        }
        if (gateOffAt >= 0 && pos >= gateOffAt) { voiceStop(); gateOffAt = -1; }
    }

    void triggerStep (int idx, double start, double dur)
    {
        currentStep.store (idx);
        const Step st = unpackStep (pattern[(size_t) idx].load());
        int root;
        if (P.seqMode == 1) root = held > 0 ? heldNotes[held - 1] : 48;
        else root = P.seqRoot + (held > 0 ? heldNotes[held - 1] - 60 : 0);
        if (! st.gate)
        {
            if (gateOpen) voiceStop();
            prevSlide = false; gateOffAt = -1;
            return;
        }
        const bool legato = prevSlide && gateOpen;
        voiceStart (root + st.note, st.accent ? 1.f : 0.8f, st.accent, legato, legato, true);
        prevSlide = st.slide;
        gateOffAt = st.slide ? -1.0 : start + dur * std::clamp ((double) P.seqGate, 0.05, 1.0) - 1e-9;
    }

    Params P;
    Transport tr;
    double sr = 44100, fsO = 88200;
    int blockPos = 0;
    Halfband hb;
    Ladder lad;
    Env fenv, aenv;
    double phase = 0, subPhase = 0;
    uint64_t rng = 0x9E3779B97F4A7C15ull;

    static constexpr int kHeld = 16;
    int heldNotes[kHeld] {}; int held = 0; float lastVel = 0.8f;
    bool gateOpen = false, hasPlayed = false, glideOn = false, curAccent = false;
    float curVel = 0.8f, glideCo = 1.f;
    double pitch = 60, target = 60;
    float accentCap = 0, accentSm = 0, bend = 0, wheel = 0;
    float cutSm = -1, resoSm = -1, volSm = -1;
    float dcX = 0, dcY = 0;

    double lfoPhase = 0, lfoLast = 0; float lfoHeld = 0, lfoSm = 0;

    std::vector<float> dlyL, dlyR; int dlyLen = 1, dlyW = 0; double dlySm = -1; float dlyWet = 0;
    float lpL = 0, lpR = 0, hpL = 0, hpR = 0;

    bool seqWasActive = false, prevSlide = false; int64_t lastStepNum = INT64_MIN; double gateOffAt = -1, seqClock = 0;
};
} // namespace ml
