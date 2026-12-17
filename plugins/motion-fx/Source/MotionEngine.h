#pragma once
// Motion FX DSP engine: glitch sequencer -> half-time -> stutter edit -> drawn-LFO shapers -> tremolo -> auto-pan.
// Header-only and JUCE-free so Tests/engine_test.cpp can drive it directly.
#include "MotionExtras.h"
#include "Shape.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace motion
{
constexpr float kPi = 3.14159265358979f;
constexpr int kLanes = 4;
constexpr int kSteps = 16;

enum Target { Volume, LowPass, HighPass, BandPass, Pan, Width, Crush, Drive, Wobble, NumTargets };
enum Band { FullBand, LowBand, MidBand, HighBand };
enum Trigger { TrigSync, TrigFree, TrigAudio, TrigMidi };
enum HalfMode { HalfTape, HalfKeepPitch };
enum GlitchFx { GOff, GRepeat, GReverse, GTapeStop, GSlow, GOctUp, GCrush, GGate, GFilter, NumGlitchFx };

struct Division { const char* name; float beats; };
inline const std::vector<Division>& divisions()
{
    static const std::vector<Division> d = {
        { "8 bars", 32.f }, { "4 bars", 16.f }, { "2 bars", 8.f }, { "1 bar", 4.f },
        { "1/2D", 3.f }, { "1/2", 2.f }, { "1/2T", 4.f / 3.f },
        { "1/4D", 1.5f }, { "1/4", 1.f }, { "1/4T", 2.f / 3.f },
        { "1/8D", 0.75f }, { "1/8", 0.5f }, { "1/8T", 1.f / 3.f },
        { "1/16D", 0.375f }, { "1/16", 0.25f }, { "1/16T", 1.f / 6.f }, { "1/32", 0.125f },
    };
    return d;
}

struct LaneParams
{
    bool on = false;
    int target = Volume;
    int band = FullBand;
    bool sync = true;
    float beats = 1.f;      // cycle length when synced
    float hz = 1.f;         // cycle rate when free
    float depth = 1.f;      // 0..1
    float phase = 0.f;      // 0..1 offset
    int trigger = TrigSync;
    float res = 0.3f;       // filter resonance 0..1
};

struct Params
{
    // shapers
    bool shaperOn = true;
    std::array<LaneParams, kLanes> lane {};
    float xoverLo = 200.f, xoverHi = 2500.f;
    float smoothMs = 2.f;
    float trigThreshDb = -30.f;
    float shaperMix = 1.f;

    // half-time
    bool htOn = false;
    float htSpeed = 0.5f;
    float htCycleBeats = 4.f;
    int htMode = HalfTape;
    float htSmoothMs = 10.f;
    float htTone = 20000.f;
    float htMix = 1.f;
    bool tapeStop = false;
    float tapeStopMs = 600.f;

    // glitch
    bool glOn = false;
    float glStepBeats = 0.25f;
    int glLength = 16;
    std::array<int, kSteps> glSteps {};
    float glRepeatBeats = 0.0625f;
    float glCrush = 0.6f;
    float glFilterRes = 0.5f;
    float glChance = 1.f;
    float glVariation = 0.f;
    float glMix = 1.f;

    // stutter edit (wave 2)
    bool stOn = false;
    float stBeats = 0.125f;
    float stGate = 1.f;
    float stDecay = 0.f;
    float stAccel = 0.f;
    bool stReverse = false;
    float stMix = 1.f;

    // tremolo (wave 2)
    bool tremOn = false;
    int tremShape = 0;
    bool tremSync = true;
    float tremBeats = 0.5f;
    float tremHz = 5.f;
    float tremDepth = 0.5f;
    float tremStereo = 0.f;     // 0..1 = 0..180 degrees between left and right

    // auto-pan (wave 2)
    bool panOn = false;
    int panShape = 0;
    bool panSync = true;
    float panBeats = 2.f;
    float panHz = 0.5f;
    float panDepth = 0.7f;
    float panPhase = 0.f;       // 0..1 offset

    float outDb = 0.f;

    // host
    double bpm = 120.0;
    double ppq = 0.0;
    bool hostPlaying = false;
};

// ---------------------------------------------------------------- building blocks
// Topology-preserving state-variable filter (Simper). Stable under fast modulation.
struct Svf
{
    float ic1 = 0.f, ic2 = 0.f;
    float a1 = 1.f, a2 = 0.f, a3 = 0.f, k = 1.41421f;
    void reset() { ic1 = ic2 = 0.f; }
    void set (float fc, float q, float sr)
    {
        fc = std::clamp (fc, 10.f, 0.45f * sr);
        const float g = std::tan (kPi * fc / sr);
        k = 1.f / std::max (0.1f, q);
        a1 = 1.f / (1.f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    // returns lp, writes bp and hp
    inline float tick (float x, float& bp, float& hp)
    {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.f * v1 - ic1;
        ic2 = 2.f * v2 - ic2;
        bp = v1;
        hp = x - k * v1 - v2;
        return v2;
    }
    inline float lp (float x) { float b, h; return tick (x, b, h); }
    inline float hpf (float x) { float b, h; tick (x, b, h); return h; }
};

// 4th-order Linkwitz-Riley low/high pair (two cascaded Butterworth SVF stages).
struct LR4
{
    Svf l1, l2, h1, h2;
    void set (float fc, float sr) { for (auto* f : { &l1, &l2, &h1, &h2 }) f->set (fc, 0.70710678f, sr); }
    void reset() { for (auto* f : { &l1, &l2, &h1, &h2 }) f->reset(); }
    inline void split (float x, float& lo, float& hi) { lo = l2.lp (l1.lp (x)); hi = h2.hpf (h1.hpf (x)); }
};

// Three-band crossover whose bands sum back to an allpass (flat magnitude).
struct Crossover
{
    LR4 a, b, comp;
    void set (float lo, float hi, float sr)
    {
        hi = std::max (hi, lo * 1.5f);
        a.set (lo, sr); b.set (hi, sr); comp.set (hi, sr);
    }
    void reset() { a.reset(); b.reset(); comp.reset(); }
    inline void process (float x, float& lo, float& mid, float& hi)
    {
        float rest, l1, h1;
        a.split (x, lo, rest);
        b.split (rest, mid, hi);
        comp.split (lo, l1, h1); // allpass at the upper crossover keeps the low band in phase
        lo = l1 + h1;
    }
};

// Ring buffer with Hermite reads; positions are absolute sample counts.
struct Ring
{
    std::vector<float> d;
    int64_t mask = 0;
    void allocate (int minSize)
    {
        int n = 1;
        while (n < minSize) n <<= 1;
        d.assign ((size_t) n, 0.f);
        mask = n - 1;
    }
    void clear() { std::fill (d.begin(), d.end(), 0.f); }
    inline void write (int64_t pos, float v) { d[(size_t) (pos & mask)] = v; }
    inline float at (int64_t pos) const { return d[(size_t) (pos & mask)]; }
    // Reads never look past `newest` (the last written index), so a read head can sit right on it.
    inline float read (double pos, int64_t newest) const
    {
        pos = std::min (pos, (double) newest);
        const double fl = std::floor (pos);
        const int64_t i = (int64_t) fl;
        const float t = (float) (pos - fl);
        const float xm1 = at (i - 1), x0 = at (i), x1 = at (std::min (i + 1, newest)), x2 = at (std::min (i + 2, newest));
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * t + c2) * t + c1) * t + x0;
    }
};

struct Rng
{
    uint32_t s = 0x9E3779B9u;
    inline uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    inline float uni() { return (float) (next() >> 8) * (1.f / 16777216.f); }
};

inline float dbToGain (float db) { return std::pow (10.f, db / 20.f); }

// ---------------------------------------------------------------- shaper lane
struct Lane
{
    Svf f[2];
    float hold[2] = { 0.f, 0.f };
    int holdCount = 0;
    Ring wob[2];
    float smoothV = 1.f;
    float onAmt = 0.f;
    float depthS = 1.f;   // smoothed depth
    double phase = 0.0;
    bool oneShotDone = true;
    int lastTarget = -1;

    void prepare (double sr)
    {
        for (auto& w : wob) w.allocate ((int) (sr * 0.03) + 8);
        reset();
    }
    void reset()
    {
        for (auto& x : f) x.reset();
        for (auto& w : wob) w.clear();
        hold[0] = hold[1] = 0.f;
        holdCount = 0;
        smoothV = 1.f;
        phase = 0.0;
        oneShotDone = true;
    }
};

// ---------------------------------------------------------------- engine
class Engine
{
public:
    ShapeTable tables[kLanes];

    // for the UI
    std::atomic<float> lanePhase[kLanes];
    std::atomic<float> laneValue[kLanes];
    std::atomic<int> glitchStep { -1 };
    std::atomic<int> glitchFx { 0 };
    std::atomic<float> halfProgress { 0.f };

    Engine()
    {
        for (auto& a : lanePhase) a.store (0.f);
        for (auto& a : laneValue) a.store (1.f);
    }

    void prepare (double sampleRate, int maxBlock = 512)
    {
        sr = sampleRate > 0 ? sampleRate : 44100.0;
        for (auto& l : lanes) l.prepare (sr);
        stutter.prepare (sr);
        const int big = (int) (sr * 14.0); // 2 bars at 35 bpm
        for (auto& r : htBuf) r.allocate (big);
        for (auto& r : glBuf) r.allocate ((int) (sr * 10.0));
        tmpR.assign ((size_t) std::max (4096, maxBlock), 0.f); // headroom: hosts may exceed the announced block size
        reset();
    }

    void reset()
    {
        for (auto& l : lanes) l.reset();
        for (auto& x : xo) x.reset();
        for (auto& r : htBuf) r.clear();
        for (auto& r : glBuf) r.clear();
        for (auto& s : htTone) s.reset();
        for (auto& s : glFilt) s.reset();
        writePos = 0;
        envFast = envSlow = 0.f; holdOff = 0;
        htCycleIdx = INT64_MIN; htCounter = 0; htCycleStart = 0; htRead = 0; htOldRead = 0; htFade = 1.f;
        htRate = 1.f; htWet = 0.f; grainsInit = false;
        for (auto& g : grains) g = {};
        glStepIdx = INT64_MIN; glCounter = 0; glStepStart = 0; glCurFx = GOff; glT = 0; glStepLen = 1;
        glTapePos = 0; glAmt = 0.f; glCrushHold[0] = glCrushHold[1] = 0.f; glCrushCount = 0;
        internalBeats = 0.0;
        smoothInit = false;
        stutter.reset();
        for (auto& x : tremLfo) x.reset();
        panLfo.reset();
        tremAmt = panAmt = 0.f; tremDepthS = panDepthS = 0.f;
    }

    // midiTriggers: sample offsets within this block of incoming note-ons (for MIDI-triggered lanes)
    void process (float* L, float* R, int n, const Params& p, const int* midiTriggers = nullptr, int numMidi = 0)
    {
        if (n <= 0 || L == nullptr) return;
        const bool mono = (R == nullptr);
        if (mono)
        {
            if (tmpR.empty()) return;   // not prepared
            if ((int) tmpR.size() < n)
            {   // never allocate on the audio thread: process an oversized mono block in chunks
                for (int o = 0; o < n; o += (int) tmpR.size())
                    process (L + o, nullptr, std::min ((int) tmpR.size(), n - o), p, nullptr, 0);
                return;
            }
            std::copy (L, L + n, tmpR.begin());
            R = tmpR.data();
        }

        const double bpm = std::clamp (p.bpm > 1.0 ? p.bpm : 120.0, 20.0, 999.0);
        const double beatsPerSample = bpm / (60.0 * sr);
        const double spb = 60.0 * sr / bpm; // samples per beat
        const float srf = (float) sr;

        for (auto& x : xo) x.set (p.xoverLo, p.xoverHi, srf);
        for (int c = 0; c < 2; ++c) htTone[c].set (std::clamp (p.htTone, 200.f, 20000.f), 0.7071f, srf);

        const float smoothCoef = 1.f - std::exp (-1.f / (std::max (0.05f, p.smoothMs) * 0.001f * srf));
        const float rampCoef = 1.f - std::exp (-1.f / (0.01f * srf));     // 10 ms on/off ramps
        const float trigLin = dbToGain (p.trigThreshDb);
        const float outGain = dbToGain (p.outDb);
        int midiIdx = 0;
        // level-type controls glide over ~10 ms so automation and knob moves don't zipper
        const float tShMix = std::clamp (p.shaperMix, 0.f, 1.f), tHtMix = std::clamp (p.htMix, 0.f, 1.f), tGlMix = std::clamp (p.glMix, 0.f, 1.f);
        const float tStMix = std::clamp (p.stMix, 0.f, 1.f);
        const float fastCoef = 1.f - std::exp (-1.f / (0.003f * srf));   // 3 ms: stutter engages almost instantly
        extras::Stutter::Settings stSet;
        stSet.on = p.stOn; stSet.beats = p.stBeats; stSet.gate = p.stGate; stSet.decay = p.stDecay;
        stSet.accel = p.stAccel; stSet.reverse = p.stReverse;
        const float lfoCoef = 1.f - std::exp (-1.f / (0.002f * srf));    // 2 ms smoothing on the tremolo/pan LFOs
        monoMode = mono;
        if (! smoothInit)
        {
            sOut = outGain; sShMix = tShMix; sHtMix = tHtMix; sGlMix = tGlMix; sStMix = tStMix;
            for (int k = 0; k < kLanes; ++k) lanes[k].depthS = std::clamp (p.lane[(size_t) k].depth, 0.f, 1.f);
            smoothInit = true;
        }

        for (int i = 0; i < n; ++i)
        {
            const double ppqNow = p.hostPlaying ? p.ppq + i * beatsPerSample : internalBeats;
            float l = L[i], r = R[i];
            if (! std::isfinite (l)) l = 0.f;
            if (! std::isfinite (r)) r = 0.f;

            // ---- transient detector (pre-FX input) for audio-triggered lanes
            bool audioTrig = false;
            {
                const float m = 0.5f * (std::fabs (l) + std::fabs (r));
                const float fa = m > envFast ? 0.6f : 0.0021f;
                const float sa = m > envSlow ? 0.0007f : 0.00014f;
                envFast += (m - envFast) * fa;
                envSlow += (m - envSlow) * sa;
                if (holdOff > 0) --holdOff;
                else if (envFast > trigLin && envFast > envSlow * 2.f)
                {
                    audioTrig = true;
                    holdOff = (int) (0.06 * sr);
                }
            }
            bool midiTrig = false;
            while (midiTriggers && midiIdx < numMidi && midiTriggers[midiIdx] <= i) { midiTrig = true; ++midiIdx; }

            writePos++;
            sOut += (outGain - sOut) * rampCoef;
            sShMix += (tShMix - sShMix) * rampCoef;
            sHtMix += (tHtMix - sHtMix) * rampCoef;
            sGlMix += (tGlMix - sGlMix) * rampCoef;
            sStMix += (tStMix - sStMix) * rampCoef;
            for (int k = 0; k < kLanes; ++k) lanes[k].depthS += (std::clamp (p.lane[(size_t) k].depth, 0.f, 1.f) - lanes[k].depthS) * rampCoef;

            // ---- 1. glitch sequencer
            processGlitch (l, r, p, ppqNow, spb, rampCoef);

            // ---- 2. half-time
            processHalf (l, r, p, ppqNow, spb, rampCoef);

            // ---- 3. stutter edit
            stutter.process (l, r, stSet, spb, sr, fastCoef, sStMix);

            // ---- 4. shapers
            if (p.shaperOn) processShapers (l, r, p, ppqNow, beatsPerSample, smoothCoef, rampCoef, audioTrig, midiTrig);
            else for (auto& ln : lanes) ln.onAmt = 0.f;

            // ---- 5. tremolo, 6. auto-pan
            processTremPan (l, r, p, ppqNow, rampCoef, lfoCoef);

            L[i] = l * sOut;
            R[i] = r * sOut;
            internalBeats += beatsPerSample;
        }
        if (internalBeats > 1.0e6) internalBeats = std::fmod (internalBeats, 128.0);

        if (mono)
            for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + R[i]);
    }

private:
    double sr = 44100.0;
    Lane lanes[kLanes];
    Crossover xo[2];
    std::vector<float> tmpR;
    int64_t writePos = 0;
    double internalBeats = 0.0;
    float envFast = 0.f, envSlow = 0.f;
    int holdOff = 0;
    bool smoothInit = false;
    float sOut = 1.f, sShMix = 1.f, sHtMix = 1.f, sGlMix = 1.f, sStMix = 1.f;
    extras::Stutter stutter;
    extras::Lfo tremLfo[2], panLfo;
    float tremAmt = 0.f, panAmt = 0.f, tremDepthS = 0.f, panDepthS = 0.f;
    bool monoMode = false;

    // ---------------------------------------------------------- tremolo and auto-pan
    void processTremPan (float& l, float& r, const Params& p, double ppqNow, float rampCoef, float lfoCoef)
    {
        tremAmt += ((p.tremOn ? 1.f : 0.f) - tremAmt) * rampCoef;
        panAmt += ((p.panOn ? 1.f : 0.f) - panAmt) * rampCoef;
        tremDepthS += (std::clamp (p.tremDepth, 0.f, 1.f) - tremDepthS) * rampCoef;
        panDepthS += (std::clamp (p.panDepth, 0.f, 1.f) - panDepthS) * rampCoef;
        if (tremAmt < 1.0e-4f && ! p.tremOn) tremAmt = 0.f;
        if (panAmt < 1.0e-4f && ! p.panOn) panAmt = 0.f;
        if (tremAmt <= 0.f && panAmt <= 0.f)
        {   // keep the phases moving so switching on doesn't jump
            if (! p.tremSync) for (auto& x : tremLfo) x.phase += std::clamp ((double) p.tremHz, 0.01, 50.0) / sr, x.phase -= std::floor (x.phase);
            if (! p.panSync) panLfo.phase += std::clamp ((double) p.panHz, 0.01, 50.0) / sr, panLfo.phase -= std::floor (panLfo.phase);
            return;
        }
        if (tremAmt > 0.f)
        {
            const double off[2] = { 0.0, 0.5 * (double) std::clamp (p.tremStereo, 0.f, 1.f) };
            float g[2];
            for (int c = 0; c < 2; ++c)
            {
                const float v = tremLfo[c].tick (p.tremShape, p.tremSync, std::max (1.0e-3f, p.tremBeats), p.tremHz, ppqNow, off[c], sr, lfoCoef);
                const float u = 0.5f + 0.5f * v;                      // 0..1, 1 = full level
                g[c] = 1.f - tremAmt * tremDepthS * (1.f - u);
            }
            l *= g[0]; r *= g[1];
        }
        if (panAmt > 0.f && ! monoMode)
        {
            const float v = panLfo.tick (p.panShape, p.panSync, std::max (1.0e-3f, p.panBeats), p.panHz, ppqNow, (double) p.panPhase, sr, lfoCoef);
            const float pan = std::clamp (panAmt * panDepthS * v, -1.f, 1.f);
            const float ang = (pan + 1.f) * 0.25f * kPi;              // equal power, 1.0 gain at the centre
            l *= std::cos (ang) * 1.41421356f;
            r *= std::sin (ang) * 1.41421356f;
        }
    }

    // ---------------------------------------------------------- shapers
    void processShapers (float& l, float& r, const Params& p, double ppqNow, double beatsPerSample,
                         float smoothCoef, float rampCoef, bool audioTrig, bool midiTrig)
    {
        bool anyBand = false, anyActive = false;
        for (int k = 0; k < kLanes; ++k)
        {
            auto& ln = lanes[k];
            const auto& lp = p.lane[(size_t) k];
            ln.onAmt += ((lp.on ? 1.f : 0.f) - ln.onAmt) * rampCoef;
            if (ln.onAmt < 1.0e-4f && ! lp.on) { ln.onAmt = 0.f; continue; }
            anyActive = true;
            if (lp.band != FullBand) anyBand = true;
        }
        if (! anyActive) return;

        const float dryL = l, dryR = r;
        float bl[3] = { 0.f, 0.f, 0.f }, br[3] = { 0.f, 0.f, 0.f };
        // The crossover always runs so its filters are warm when a lane switches to a band.
        xo[0].process (l, bl[0], bl[1], bl[2]);
        xo[1].process (r, br[0], br[1], br[2]);
        float vals[kLanes] = { 1.f, 1.f, 1.f, 1.f };

        for (int k = 0; k < kLanes; ++k)
        {
            auto& ln = lanes[k];
            const auto& lp = p.lane[(size_t) k];
            // advance phase even when off so lanes stay in time
            const float v = advanceLane (ln, lp, k, ppqNow, beatsPerSample, smoothCoef, audioTrig, midiTrig);
            vals[k] = v;
            if (ln.onAmt <= 0.f || lp.band == FullBand) continue;
            const int bi = lp.band - 1;
            float x0 = bl[bi], x1 = br[bi];
            float y0 = x0, y1 = x1;
            applyTarget (ln, lp, v, y0, y1);
            bl[bi] = x0 + (y0 - x0) * ln.onAmt;
            br[bi] = x1 + (y1 - x1) * ln.onAmt;
        }

        if (anyBand) { l = bl[0] + bl[1] + bl[2]; r = br[0] + br[1] + br[2]; }

        for (int k = 0; k < kLanes; ++k)
        {
            auto& ln = lanes[k];
            const auto& lp = p.lane[(size_t) k];
            if (ln.onAmt <= 0.f || lp.band != FullBand) continue;
            float y0 = l, y1 = r;
            applyTarget (ln, lp, vals[k], y0, y1);
            l += (y0 - l) * ln.onAmt;
            r += (y1 - r) * ln.onAmt;
        }

        const float mix = sShMix;
        l = dryL + (l - dryL) * mix;
        r = dryR + (r - dryR) * mix;
    }

    float advanceLane (Lane& ln, const LaneParams& lp, int k, double ppqNow, double beatsPerSample,
                       float smoothCoef, bool audioTrig, bool midiTrig)
    {
        const double cycleBeats = std::max (1.0e-3, (double) lp.beats);
        const double inc = lp.sync ? beatsPerSample / cycleBeats : std::clamp ((double) lp.hz, 0.01, 50.0) / sr;
        double ph;
        float v;
        switch (lp.trigger)
        {
            case TrigSync:
                if (lp.sync)
                {
                    ln.phase = ppqNow / cycleBeats;
                    ln.phase -= std::floor (ln.phase);
                }
                else
                {
                    ln.phase += inc;
                    ln.phase -= std::floor (ln.phase);
                }
                ph = ln.phase + lp.phase;
                ph -= std::floor (ph);
                v = tables[k].read ((float) ph);
                break;
            case TrigFree:
                ln.phase += inc;
                ln.phase -= std::floor (ln.phase);
                ph = ln.phase + lp.phase;
                ph -= std::floor (ph);
                v = tables[k].read ((float) ph);
                break;
            default: // audio or MIDI: one-shot from the trigger, then hold the end value
            {
                const bool trig = (lp.trigger == TrigAudio) ? audioTrig : midiTrig;
                if (trig) { ln.phase = 0.0; ln.oneShotDone = false; }
                if (! ln.oneShotDone)
                {
                    ln.phase += inc;
                    if (ln.phase >= 1.0) { ln.phase = 1.0; ln.oneShotDone = true; }
                }
                ph = ln.oneShotDone ? 1.0 : ln.phase;
                v = tables[k].read ((float) ph);
                break;
            }
        }
        ln.smoothV += (v - ln.smoothV) * smoothCoef;
        lanePhase[k].store ((float) ph, std::memory_order_relaxed);
        laneValue[k].store (ln.smoothV, std::memory_order_relaxed);
        return ln.smoothV;
    }

    void applyTarget (Lane& ln, const LaneParams& lp, float v, float& l, float& r)
    {
        if (ln.lastTarget != lp.target)
        {
            ln.f[0].reset(); ln.f[1].reset();
            ln.wob[0].clear(); ln.wob[1].clear();
            ln.lastTarget = lp.target;
        }
        const float depth = ln.depthS;
        const float e = depth * (1.f - std::clamp (v, 0.f, 1.f)); // 0 = no effect at the top of the curve
        const float srf = (float) sr;
        const float q = 0.6f + std::clamp (lp.res, 0.f, 1.f) * 9.f;
        switch (lp.target)
        {
            case Volume:
            {
                const float g = (1.f - e);
                l *= g * g; r *= g * g; // squared: reads closer to a fader
                break;
            }
            case LowPass:
            {
                ln.f[0].set (20000.f * std::pow (0.0025f, e), q, srf);
                ln.f[1].a1 = ln.f[0].a1; ln.f[1].a2 = ln.f[0].a2; ln.f[1].a3 = ln.f[0].a3; ln.f[1].k = ln.f[0].k;
                l = ln.f[0].lp (l); r = ln.f[1].lp (r);
                break;
            }
            case HighPass:
            {
                ln.f[0].set (20.f * std::pow (400.f, e), q, srf);
                ln.f[1].a1 = ln.f[0].a1; ln.f[1].a2 = ln.f[0].a2; ln.f[1].a3 = ln.f[0].a3; ln.f[1].k = ln.f[0].k;
                l = ln.f[0].hpf (l); r = ln.f[1].hpf (r);
                break;
            }
            case BandPass:
            {
                ln.f[0].set (120.f * std::pow (60.f, std::clamp (v, 0.f, 1.f)), q, srf);
                ln.f[1].a1 = ln.f[0].a1; ln.f[1].a2 = ln.f[0].a2; ln.f[1].a3 = ln.f[0].a3; ln.f[1].k = ln.f[0].k;
                float b0, h0, b1, h1;
                ln.f[0].tick (l, b0, h0); ln.f[1].tick (r, b1, h1);
                const float kk = ln.f[0].k;
                l += (b0 * kk * 1.4f - l) * depth;
                r += (b1 * kk * 1.4f - r) * depth;
                break;
            }
            case Pan:
            {
                const float pan = depth * (2.f * v - 1.f);
                if (pan > 0.f) l *= (1.f - pan); else r *= (1.f + pan);
                break;
            }
            case Width:
            {
                const float w = 1.f + depth * (2.f * v - 1.f);
                const float m = 0.5f * (l + r), s = 0.5f * (l - r) * w;
                l = m + s; r = m - s;
                break;
            }
            case Crush:
            {
                const float bits = 16.f - 13.f * e;
                const int hold = 1 + (int) (e * e * 24.f);
                if (++ln.holdCount >= hold)
                {
                    ln.holdCount = 0;
                    const float steps = std::pow (2.f, bits - 1.f);
                    ln.hold[0] = std::round (std::clamp (l, -1.f, 1.f) * steps) / steps;
                    ln.hold[1] = std::round (std::clamp (r, -1.f, 1.f) * steps) / steps;
                }
                if (e > 0.002f) { l = ln.hold[0]; r = ln.hold[1]; }
                break;
            }
            case Drive:
            {
                const float g = 1.f + e * 24.f;
                const float comp = 1.f / std::sqrt (g);
                l = std::tanh (l * g) * comp; r = std::tanh (r * g) * comp;
                break;
            }
            case Wobble:
            default:
            {
                ln.wob[0].write (writePos, l);
                ln.wob[1].write (writePos, r);
                const double d = 2.0 + (double) e * 0.012 * sr; // up to 12 ms of pitch-bending delay
                l = ln.wob[0].read ((double) writePos - d, writePos);
                r = ln.wob[1].read ((double) writePos - d, writePos);
                break;
            }
        }
    }

    // ---------------------------------------------------------- half-time
    Ring htBuf[2];
    Svf htTone[2];
    int64_t htCycleIdx = INT64_MIN, htCounter = 0;
    double htCycleStart = 0, htRead = 0, htOldRead = 0;
    float htFade = 1.f, htRate = 1.f, htWet = 0.f;
    struct Grain { double src = 0; int age = 0; int len = 1; bool live = false; };
    Grain grains[2];
    int grainTimer = 0;
    bool grainsInit = false;

    void processHalf (float& l, float& r, const Params& p, double ppqNow, double spb, float rampCoef)
    {
        htBuf[0].write (writePos, l);
        htBuf[1].write (writePos, r);

        const bool active = p.htOn || p.tapeStop;
        htWet += ((active ? 1.f : 0.f) - htWet) * rampCoef;
        const float speed = p.htOn ? std::clamp (p.htSpeed, 0.1f, 1.f) : 1.f;

        // tape stop: playback rate glides to zero, and back up when released
        const float stopCoef = 1.f / std::max (1.f, p.tapeStopMs * 0.001f * (float) sr);
        if (p.tapeStop) htRate = std::max (0.f, htRate - stopCoef);
        else htRate = std::min (1.f, htRate + stopCoef * 2.f);

        // cycle boundaries: where playback jumps back to "now" and starts again at the slow speed
        const double cycleBeats = std::max (0.25, (double) p.htCycleBeats);
        bool newCycle = false;
        double offset = 0;
        if (p.hostPlaying)
        {
            const int64_t idx = (int64_t) std::floor (ppqNow / cycleBeats);
            if (idx != htCycleIdx)
            {
                newCycle = true;
                offset = (ppqNow - (double) idx * cycleBeats) * spb;
                htCycleIdx = idx;
            }
            htCounter = 0;
        }
        else
        {
            const int64_t len = std::max<int64_t> (64, (int64_t) (cycleBeats * spb));
            if (htCycleIdx == INT64_MIN || ++htCounter >= len) { newCycle = true; htCounter = 0; htCycleIdx = 0; }
        }
        if (newCycle && ! p.tapeStop && htRate > 0.999f)
        {
            htOldRead = htRead;
            htFade = 0.f;
            htCycleStart = (double) writePos - std::min (offset, 4.0 * sr);
            htRead = htCycleStart + speed * ((double) writePos - htCycleStart);
        }

        const double step = (double) speed * htRate;
        htRead += step;
        htOldRead += step;
        const double newest = (double) writePos;
        htRead = std::min (htRead, newest);
        htOldRead = std::min (htOldRead, newest);
        if (htWet < 1.0e-4f && ! active) { htRead = htOldRead = newest; htFade = 1.f; return; }

        float wl, wr;
        if (p.htMode == HalfKeepPitch && p.htOn)
        {
            // two overlapping Hann grains read at normal speed from the slowly advancing position
            const int glen = std::max (64, (int) (0.07 * sr));
            if (! grainsInit) { grainTimer = 0; grainsInit = true; }
            if (--grainTimer <= 0)
            {
                int slot = 0;
                if (grains[0].live) slot = (! grains[1].live || grains[1].age > grains[0].age) ? 1 : 0;
                Grain& g = grains[slot];
                g.src = htRead - glen;
                g.age = 0; g.len = glen; g.live = true;
                grainTimer = glen / 2;
            }
            wl = wr = 0.f;
            for (auto& g : grains)
            {
                if (! g.live) continue;
                const float t = (float) g.age / (float) g.len;
                const float w = 0.5f - 0.5f * std::cos (2.f * kPi * t);
                const double pos = std::min (g.src + g.age * htRate, newest);
                wl += htBuf[0].read (pos, writePos) * w;
                wr += htBuf[1].read (pos, writePos) * w;
                if (++g.age >= g.len) g.live = false;
            }
        }
        else
        {
            grainsInit = false;
            wl = htBuf[0].read (htRead, writePos);
            wr = htBuf[1].read (htRead, writePos);
            if (htFade < 1.f)
            {
                const float fadeInc = 1.f / std::max (1.f, p.htSmoothMs * 0.001f * (float) sr);
                const float ol = htBuf[0].read (htOldRead, writePos), orr = htBuf[1].read (htOldRead, writePos);
                const float a = std::sin (0.5f * kPi * htFade), b = std::cos (0.5f * kPi * htFade);
                wl = wl * a + ol * b;
                wr = wr * a + orr * b;
                htFade = std::min (1.f, htFade + fadeInc);
            }
        }
        if (htRate < 1.f) { const float g = std::min (1.f, htRate * 4.f); wl *= g; wr *= g; } // tape loses level as it stops
        if (p.htTone < 19500.f) { wl = htTone[0].lp (wl); wr = htTone[1].lp (wr); }

        const float mix = sHtMix * htWet;
        const float mixTape = p.htOn ? mix : htWet; // tape stop alone is always fully wet
        l += (wl - l) * mixTape;
        r += (wr - r) * mixTape;
        halfProgress.store (p.hostPlaying ? (float) ((ppqNow - (double) htCycleIdx * cycleBeats) / cycleBeats)
                                          : (float) ((double) htCounter / std::max (1.0, cycleBeats * spb)),
                            std::memory_order_relaxed);
    }

    // ---------------------------------------------------------- glitch
    Ring glBuf[2];
    Svf glFilt[2];
    Rng rng;
    int64_t glStepIdx = INT64_MIN, glCounter = 0;
    double glStepStart = 0, glTapePos = 0, glTapeRate = 1.0;
    int glCurFx = GOff;
    int64_t glT = 0, glStepLen = 1;
    float glAmt = 0.f;
    float glCrushHold[2] = { 0.f, 0.f };
    int glCrushCount = 0;

    void processGlitch (float& l, float& r, const Params& p, double ppqNow, double spb, float rampCoef)
    {
        glBuf[0].write (writePos, l);
        glBuf[1].write (writePos, r);
        if (! p.glOn && glAmt < 1.0e-4f)
        {
            glAmt = 0.f; glStepIdx = INT64_MIN; glitchStep.store (-1, std::memory_order_relaxed);
            return;
        }

        const double stepBeats = std::max (1.0 / 32.0, (double) p.glStepBeats);
        const int len = std::clamp (p.glLength, 1, kSteps);
        glStepLen = std::max<int64_t> (32, (int64_t) (stepBeats * spb));
        bool newStep = false;
        int64_t offset = 0;
        int stepNo = 0;
        if (p.hostPlaying)
        {
            const int64_t idx = (int64_t) std::floor (ppqNow / stepBeats);
            if (idx != glStepIdx)
            {
                newStep = true;
                offset = (int64_t) ((ppqNow - (double) idx * stepBeats) * spb);
                glStepIdx = idx;
            }
            stepNo = (int) (((glStepIdx % len) + len) % len);
            glCounter = 0;
        }
        else
        {
            if (glStepIdx == INT64_MIN) { glStepIdx = 0; newStep = true; glCounter = 0; }
            else if (++glCounter >= glStepLen) { glCounter = 0; ++glStepIdx; newStep = true; }
            stepNo = (int) (glStepIdx % len);
        }

        if (newStep)
        {
            glStepStart = (double) (writePos - std::min<int64_t> (offset, glStepLen));
            int fx = std::clamp (p.glSteps[(size_t) stepNo], 0, NumGlitchFx - 1);
            if (fx != GOff && rng.uni() > p.glChance) fx = GOff;
            if (rng.uni() < p.glVariation) fx = 1 + (int) (rng.uni() * (float) (NumGlitchFx - 1)) % (NumGlitchFx - 1);
            glCurFx = p.glOn ? fx : GOff;
            glTapePos = glStepStart;
            glTapeRate = 1.0;
            glFilt[0].reset(); glFilt[1].reset();
            glitchStep.store (stepNo, std::memory_order_relaxed);
            glitchFx.store (glCurFx, std::memory_order_relaxed);
        }
        glT = (int64_t) ((double) writePos - glStepStart);
        const float targetAmt = (p.glOn && glCurFx != GOff) ? 1.f : 0.f;
        glAmt += (targetAmt - glAmt) * rampCoef;
        if (glCurFx == GOff && glAmt < 1.0e-4f) return;

        const double newest = (double) writePos;
        const int64_t repLen = std::clamp<int64_t> ((int64_t) (std::max (1.0f / 64.f, p.glRepeatBeats) * spb), 32, glStepLen);
        const float fadeLen = (float) std::max (8.0, 0.002 * sr);
        auto loopEnv = [fadeLen] (int64_t t, int64_t L) {
            const float a = (float) t, b = (float) (L - t);
            return std::min (1.f, std::min (a, b) / fadeLen);
        };

        float wl = l, wr = r;
        const int64_t t = std::max<int64_t> (0, glT);
        switch (glCurFx)
        {
            case GRepeat:
            {
                const int64_t tm = t % repLen;
                const double pos = std::min (glStepStart + (double) tm, newest);
                const float e = loopEnv (tm, repLen);
                wl = glBuf[0].read (pos, writePos) * e; wr = glBuf[1].read (pos, writePos) * e;
                break;
            }
            case GReverse:
            {
                const double pos = std::min (glStepStart - 2.0 - (double) t, newest);
                const float e = loopEnv (t, glStepLen);
                wl = glBuf[0].read (pos, writePos) * e; wr = glBuf[1].read (pos, writePos) * e;
                break;
            }
            case GTapeStop:
            {
                const double x = std::min (1.0, (double) t / (double) glStepLen);
                glTapeRate = std::pow (1.0 - x, 1.5);
                glTapePos = std::min (glTapePos + glTapeRate, newest);
                wl = glBuf[0].read (glTapePos, writePos); wr = glBuf[1].read (glTapePos, writePos);
                break;
            }
            case GSlow:
            {
                const double pos = std::min (glStepStart + 0.5 * (double) t, newest);
                wl = glBuf[0].read (pos, writePos); wr = glBuf[1].read (pos, writePos);
                break;
            }
            case GOctUp:
            {
                const double L2 = (double) repLen;
                const double ph = std::fmod (2.0 * (double) t, L2);
                const double pos = std::min (glStepStart - L2 + ph, newest);
                const float e = loopEnv ((int64_t) ph, repLen);
                wl = glBuf[0].read (pos, writePos) * e; wr = glBuf[1].read (pos, writePos) * e;
                break;
            }
            case GCrush:
            {
                const float amt = std::clamp (p.glCrush, 0.f, 1.f);
                const int hold = 1 + (int) (amt * 15.f);
                const float steps = std::pow (2.f, 8.f - 5.f * amt);
                if (++glCrushCount >= hold)
                {
                    glCrushCount = 0;
                    glCrushHold[0] = std::round (std::clamp (l, -1.f, 1.f) * steps) / steps;
                    glCrushHold[1] = std::round (std::clamp (r, -1.f, 1.f) * steps) / steps;
                }
                wl = glCrushHold[0]; wr = glCrushHold[1];
                break;
            }
            case GGate:
            {
                const int64_t tm = t % repLen;
                const float open = tm < repLen / 2 ? 1.f : 0.f;
                const float e = std::min (1.f, std::min ((float) tm, (float) (repLen / 2 - tm)) / fadeLen);
                const float g = open * std::max (0.f, e);
                wl = l * g; wr = r * g;
                break;
            }
            case GFilter:
            {
                const float x = std::min (1.f, (float) t / (float) glStepLen);
                const float fc = 9000.f * std::pow (250.f / 9000.f, x);
                const float q = 0.7f + std::clamp (p.glFilterRes, 0.f, 1.f) * 8.f;
                glFilt[0].set (fc, q, (float) sr);
                glFilt[1].a1 = glFilt[0].a1; glFilt[1].a2 = glFilt[0].a2; glFilt[1].a3 = glFilt[0].a3; glFilt[1].k = glFilt[0].k;
                wl = glFilt[0].lp (l); wr = glFilt[1].lp (r);
                break;
            }
            default: break;
        }
        // fade at the step edges so steps butt together without clicks
        const float edge = std::min (1.f, std::min ((float) t + 1.f, (float) (glStepLen - t)) / fadeLen);
        const float a = glAmt * std::max (0.f, edge) * sGlMix;
        l += (wl - l) * a;
        r += (wr - r) * a;
    }
};
} // namespace motion
