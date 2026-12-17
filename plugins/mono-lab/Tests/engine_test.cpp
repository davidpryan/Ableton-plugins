// JUCE-free tests for the Mono Lab engine. Build: g++ -std=c++17 -O2 -ISource Tests/engine_test.cpp
#include "MonoEngine.h"
#include "FactoryPresets.h"
#include <cstdio>
#include <functional>

using namespace ml;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static Params defaults() { float v[NumParams]; defaultValues (v); return paramsFromValues (v); }

static double rms (const std::vector<float>& x, size_t from = 0, size_t to = 0)
{
    if (to == 0 || to > x.size()) to = x.size();
    double a = 0; for (size_t i = from; i < to; ++i) a += (double) x[i] * x[i];
    return std::sqrt (a / (double) std::max<size_t> (1, to - from));
}

// Frequency by counting rising zero crossings with linear interpolation.
static double estimateFreq (const std::vector<float>& x, double fs, size_t from)
{
    double first = -1, last = -1; int n = 0;
    for (size_t i = from + 1; i < x.size(); ++i)
        if (x[i - 1] < 0 && x[i] >= 0)
        {
            const double t = (double) (i - 1) + x[i - 1] / (x[i - 1] - x[i]);
            if (first < 0) first = t; else ++n;
            last = t;
        }
    return n > 0 ? fs * n / (last - first) : 0;
}

struct Rig
{
    Synth s; double fs; Params p; Transport t;
    Rig (double rate = 48000) : fs (rate) { s.prepare (rate); p = defaults(); s.setParams (p); }
    void set() { s.setParams (p); }
    std::vector<float> run (int samples, int block = 256, std::vector<float>* right = nullptr)
    {
        std::vector<float> L ((size_t) samples), R ((size_t) samples);
        for (int pos = 0; pos < samples; pos += block)
        {
            const int n = std::min (block, samples - pos);
            s.setParams (p);
            s.beginBlock (t);
            s.process (L.data() + pos, R.data() + pos, n);
            if (t.playing) t.ppq += n * t.bpm / 60.0 / fs;
        }
        if (right) *right = R;
        return L;
    }
};

static void testModels()
{
    const auto& m0 = filterModel (Ladder24);
    CHECK (std::fabs (m0.w180 - 1.0) < 1e-6, "ladder w180 %f", m0.w180);
    CHECK (std::fabs (m0.kOsc - 4.0) < 1e-6, "ladder kOsc %f", m0.kOsc);
    const auto& m2 = filterModel (DiodeAcid);
    CHECK (m2.w180 > 0.1 && m2.w180 < 10 && m2.kOsc > 4.0, "diode w180 %f kOsc %f", m2.w180, m2.kOsc);
    std::printf ("  diode ladder: w180 %.4f, kOsc %.3f\n", m2.w180, m2.kOsc);

    for (int model = 0; model < 3; ++model)
    {
        // DC (well below cutoff) close to the make-up-compensated level, steep slope above
        const double dc = filterResponseDb (model, 1000, 0, 20);
        CHECK (std::fabs (dc) < 1.0, "model %d dc %f", model, dc);
        const double o1 = filterResponseDb (model, 1000, 0, 4000), o2 = filterResponseDb (model, 1000, 0, 8000);
        const double slope = o1 - o2;
        const double want = model == Ladder12 ? 12 : model == Ladder24 ? 24 : 21;
        CHECK (slope > want - 7 && slope < want + 3, "model %d slope %f dB/oct", model, slope);
        // resonance: a peak at the cutoff
        const double pk = filterResponseDb (model, 1000, 0.9, 1000), below = filterResponseDb (model, 1000, 0.9, 200);
        CHECK (pk > below + 6, "model %d peak %f vs %f", model, pk, below);
        double best = -1e9, bestF = 0;
        for (double f = 500; f < 2000; f *= 1.005) { const double d = filterResponseDb (model, 1000, 0.95, f); if (d > best) { best = d; bestF = f; } }
        CHECK (std::fabs (bestF / 1000 - 1) < 0.03, "model %d peak at %f Hz", model, bestF);
    }
}

// The digital ladder (small signal) matches the analog response, so the prewarping is right.
static void testLadderMatchesAnalog()
{
    const double fs = 96000;
    for (int model = 0; model < 3; ++model)
        for (double fc : { 300.0, 2000.0, 8000.0 })
            for (double reso : { 0.0, 0.7 })
                for (double f : { fc * 0.5, fc, fc * 2.0 })
                {
                    Ladder lad; lad.setModel (model);
                    const double k = resoToK (model, reso), G = std::tan (kPi * fc / fs) / filterModel (model).w180;
                    double acc = 0; const int N = (int) fs / 2;
                    for (int i = 0; i < N; ++i)
                    {
                        const double x = 0.01 * std::sin (2 * kPi * f * i / fs);
                        const double y = lad.process (x, G, k) * resoMakeup (k);
                        if (i >= N / 2) acc += y * y;
                    }
                    const double got = 20 * std::log10 (std::sqrt (acc / (N / 2)) / (0.01 / std::sqrt (2.0)));
                    const double want = filterResponseDb (model, fc, reso, f);
                    // bilinear warping squeezes the response above the cutoff slightly at high fc
                    const double tol = f > fc * 1.5 ? 2.5 : 1.0;
                    CHECK (std::fabs (got - want) < tol, "model %d fc %.0f reso %.1f f %.0f: got %.2f dB want %.2f", model, fc, reso, f, got, want);
                }
}

static void testSelfOscillation()
{
    const double fs = 96000;
    for (int model = 0; model < 3; ++model)
    {
        Ladder lad; lad.setModel (model);
        const double fc = 880, k = resoToK (model, 1.0), G = std::tan (kPi * fc / fs) / filterModel (model).w180;
        std::vector<float> y ((size_t) fs);
        for (size_t i = 0; i < y.size(); ++i) y[i] = (float) (lad.process (i == 0 ? 0.1 : 0.0, G, k) * resoMakeup (k));
        const double r = rms (y, y.size() / 2), f = estimateFreq (y, fs, y.size() / 2);
        float mx = 0; for (auto v : y) mx = std::max (mx, std::fabs (v));
        std::printf ("  model %d self-oscillation: rms %.3f peak %.3f\n", model, r, mx);
        CHECK (r > 0.1, "model %d self-osc rms %f", model, r);
        CHECK (mx < 6.0f, "model %d self-osc peak %f", model, mx);
        CHECK (std::fabs (f / fc - 1) < 0.04, "model %d self-osc at %f Hz", model, f);
    }
}

static void testPitchAndGate()
{
    for (double fs : { 44100.0, 48000.0, 96000.0 })
    {
        Rig r (fs);
        r.p.cutoff = 18000; r.p.reso = 0; r.p.envMod = 0; r.p.drive = 0; r.p.fDrive = 0; r.p.keyTrack = 0;
        r.p.wave = 1; r.p.pw = 0.5f;   // square: clean zero crossings
        r.p.model = Ladder24;
        r.set();
        r.s.noteOn (57, 0.8f);
        auto y = r.run ((int) (fs * 0.5));
        const double f = estimateFreq (y, fs, (size_t) (fs * 0.1));
        CHECK (std::fabs (f / 220.0 - 1) < 0.01, "fs %.0f: pitch %f Hz", fs, f);
        r.s.noteOff (57);
        auto tail = r.run ((int) (fs * 0.3));
        CHECK (rms (tail, tail.size() - 2000) < 1e-4, "fs %.0f: release tail %f", fs, rms (tail, tail.size() - 2000));
        r.p.tune = 12; r.set();
        r.s.noteOn (57, 0.8f);
        y = r.run ((int) (fs * 0.4));
        CHECK (std::fabs (estimateFreq (y, fs, (size_t) (fs * 0.1)) / 440.0 - 1) < 0.01, "tune +12");
    }
}

static void testGlide()
{
    Rig r;
    r.p.glideMs = 200; r.p.glideMode = 0; r.set();
    r.s.noteOn (48, 0.8f); r.run (4800);
    CHECK (std::fabs (r.s.getPitch() - 48) < 1e-3, "first note no glide %f", r.s.getPitch());
    r.s.noteOn (60, 0.8f);                       // overlapping: legato glide
    const int starts = r.s.noteStarts;
    r.run (2400);                                // 50 ms into a 200 ms glide
    const float mid = r.s.getPitch();
    CHECK (mid > 49 && mid < 59, "glide midway %f", mid);
    r.run (14400);
    CHECK (std::fabs (r.s.getPitch() - 60) < 0.2, "glide end %f", r.s.getPitch());
    CHECK (r.s.noteStarts == starts, "no extra note starts");
    CHECK (r.s.ampEnv() > 0.5f, "legato did not retrigger to zero");
    r.s.noteOff (60);                            // back to the held 48, gliding
    r.run (2400);
    CHECK (r.s.getPitch() < 59 && r.s.getPitch() > 49, "glide back %f", r.s.getPitch());
    r.s.noteOff (48); r.run (24000);
    // detached note in Legato mode: jumps
    r.s.noteOn (72, 0.8f); r.run (48);
    CHECK (std::fabs (r.s.getPitch() - 72) < 1e-3, "detached note jumps %f", r.s.getPitch());
    r.s.noteOff (72); r.run (24000);
    // Always mode: detached notes glide too
    r.p.glideMode = 1; r.set();
    r.s.noteOn (60, 0.8f); r.run (2400);
    CHECK (r.s.getPitch() > 61 && r.s.getPitch() < 71, "always-glide %f", r.s.getPitch());
}

static void testSequencerHost()
{
    Rig r;
    r.p.seqMode = 2; r.p.seqRate = 1; r.p.seqLen = 16; r.p.seqGate = 0.5f; r.set();
    Pattern pat = parsePattern ("0 r 12 0s 7 r r 0a 0 0 0 0 0 0 0 0");
    r.s.setPattern (pat);
    r.t.playing = true; r.t.bpm = 120; r.t.ppq = 0;
    // 120 bpm 1/16 = 6000 samples per step at 48k
    std::vector<int> stepAt;
    int prev = -2;
    for (int b = 0; b < 16 * 6000 / 100; ++b)
    {
        r.run (100, 100);
        const int c = r.s.currentStep.load();
        if (c != prev) { stepAt.push_back (b * 100); prev = c; }
    }
    CHECK (stepAt.size() == 16, "steps seen %zu", stepAt.size());
    for (size_t i = 1; i < stepAt.size(); ++i) CHECK (std::abs ((stepAt[i] - stepAt[0]) - (int) i * 6000) <= 100, "step %zu at %d", i, stepAt[i]);
    // gates: 16 steps with 3 rests, one slide (step 3 into 4 counts as a start but not retrigger) => 13 starts
    CHECK (r.s.noteStarts == 13, "note starts %d", r.s.noteStarts);
    // transport stop silences
    r.t.playing = false;
    r.run (48000);
    CHECK (! r.s.isGateOpen(), "gate closed after stop");
    CHECK (r.s.currentStep.load() == -1, "no current step after stop");
}

static void testSequencerKeyAndSlide()
{
    Rig r;
    r.p.seqMode = 1; r.p.seqRate = 1; r.p.glideMs = 0; r.set();
    r.s.setPattern (parsePattern ("0s 12 0 0"));
    r.p.seqLen = 4; r.set();
    r.s.noteOn (40, 0.8f);
    r.run (64);
    CHECK (r.s.isGateOpen() && std::fabs (r.s.getPitch() - 40) < 1e-3, "key mode starts at once on the held key: %f", r.s.getPitch());
    r.run (6000);                     // into step 2: slides from 40 to 52 over the 60 ms default slide
    const float p = r.s.getPitch();
    CHECK (p > 40.5f && p < 51.5f, "slide in progress %f", p);
    r.run (4000);
    CHECK (std::fabs (r.s.getPitch() - 52) < 0.3, "slide arrived %f", r.s.getPitch());
    CHECK (r.s.noteStarts == 2, "slide is one gate: starts %d", r.s.noteStarts);
    r.s.noteOff (40);
    r.run (256);
    CHECK (! r.s.isGateOpen(), "release key stops sequencer");
}

static void testSwing()
{
    Rig r;
    r.p.seqMode = 2; r.p.swing = 0.5f; r.p.seqLen = 16; r.set();
    r.t.playing = true; r.t.ppq = 0;
    std::vector<int> at; int prev = -2;
    for (int b = 0; b < 240; ++b)
    {
        r.run (100, 100);
        const int c = r.s.currentStep.load();
        if (c != prev) { at.push_back (b * 100); prev = c; }
    }
    CHECK (at.size() >= 3, "swing steps %zu", at.size());
    if (at.size() >= 3)
    {
        CHECK (std::abs ((at[1] - at[0]) - 9000) <= 100, "swung second step at %d", at[1] - at[0]);
        CHECK (std::abs ((at[2] - at[0]) - 12000) <= 100, "pair length %d", at[2] - at[0]);
    }
}

static void testAccent()
{
    auto level = [] (bool accent)
    {
        Rig r; r.p.accent = 1; r.set();
        r.s.noteOn (45, accent ? 1.f : 0.6f);
        auto y = r.run (9600);
        return rms (y, 0, 4800);
    };
    const double a = level (true), n = level (false);
    CHECK (a > n * 1.6, "accent louder: %f vs %f", a, n);
}

static void testDelay()
{
    Rig r;
    r.p.dlyOn = true; r.p.dlyMix = 1; r.p.dlyFb = 0; r.p.dlyTime = 3; r.p.aDecayMs = 10; r.p.aSustain = 0; r.p.aReleaseMs = 5;
    r.p.cutoff = 5000; r.t.bpm = 120; r.set();
    r.s.noteOn (60, 0.9f);
    std::vector<float> R;
    auto L = r.run (48000, 256, &R);
    r.s.noteOff (60);
    // 1/4 at 120 bpm = 0.5 s; the first echo goes to the left (ping), the dry note has died by then
    const double early = rms (L, 12000, 20000), echo = rms (L, 24000, 26000);
    CHECK (echo > early * 4 && echo > 1e-3, "echo %f early %f", echo, early);
}

static void testStabilityExtremes()
{
    for (double fs : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int model = 0; model < 3; ++model)
        {
            Rig r (fs);
            r.p.model = model; r.p.reso = 1; r.p.cutoff = 18000; r.p.envMod = 1; r.p.accent = 1; r.p.fDrive = 1; r.p.drive = 1;
            r.p.driveType = model; r.p.sub = 1; r.p.noise = 1; r.p.keyTrack = 1; r.p.lfoCut = 1; r.p.lfoPitch = 1; r.p.lfoRate = 20;
            r.p.lfoShape = 4; r.p.dlyOn = true; r.p.dlyFb = 0.95f; r.p.dlyMix = 1; r.p.volumeDb = 6; r.p.tune = 24;
            r.set();
            float mx = 0; bool finite = true;
            for (int k = 0; k < 40; ++k)
            {
                if (k % 2 == 0) r.s.noteOn (20 + (k * 37) % 100, 1.f); else r.s.noteOff (20 + ((k - 1) * 37) % 100);
                r.p.cutoff = (k % 3 == 0) ? 20.f : 18000.f; r.p.reso = (k % 4) / 3.f;
                auto y = r.run ((int) (fs * 0.05), 1 + (k * 13) % 500);
                for (auto v : y) { if (! std::isfinite (v)) finite = false; mx = std::max (mx, std::fabs (v)); }
            }
            CHECK (finite, "fs %.0f model %d finite", fs, model);
            CHECK (mx < 12.f, "fs %.0f model %d peak %f", fs, model, mx);
        }
}

static void testOddBlocks()
{
    Rig r; r.s.noteOn (50, 0.9f);
    float buf[3] {};
    r.s.beginBlock (r.t); r.s.process (buf, nullptr, 0);
    r.s.process (buf, nullptr, 1); r.s.process (buf, nullptr, 3);
    CHECK (std::isfinite (buf[0]) && std::isfinite (buf[2]), "odd blocks finite (mono)");
}

static void testLevels()
{
    // default patch at a sane level; drive is level-matched within a few dB
    auto level = [] (float drive, int type)
    {
        Rig r; r.p.drive = drive; r.p.driveType = type; r.p.aSustain = 1; r.set();
        r.s.noteOn (45, 0.8f);
        auto y = r.run (24000);
        return 20 * std::log10 (rms (y, 4800) + 1e-9);
    };
    const double clean = level (0, 0);
    std::printf ("  default level %.1f dBFS RMS\n", clean);
    CHECK (clean > -30 && clean < -6, "default level %f", clean);
    for (int t = 0; t < 3; ++t)
    {
        const double d = level (1, t);
        CHECK (std::fabs (d - clean) < 9, "drive type %d level %f vs %f", t, d, clean);
    }
}

static void testPatterns()
{
    Pattern p = parsePattern ("0a -12 24s 5r 3as");
    CHECK (p[0].accent && p[0].gate && p[0].note == 0, "parse 0a");
    CHECK (p[1].note == -12 && ! p[1].accent, "parse -12");
    CHECK (p[2].note == 24 && p[2].slide, "parse 24s");
    CHECK (! p[3].gate && p[3].note == 5, "parse rest");
    CHECK (p[4].accent && p[4].slide, "parse 3as");
    CHECK (! p[5].gate, "missing steps are rests");
    const auto again = parsePattern (patternToString (p).c_str());
    for (int i = 0; i < kMaxSteps; ++i)
    {
        CHECK (packStep (again[(size_t) i]) == packStep (p[(size_t) i]), "round trip step %d", i);
        CHECK (packStep (unpackStep (packStep (p[(size_t) i]))) == packStep (p[(size_t) i]), "pack round trip %d", i);
    }
    CHECK (parsePattern ("99 -40")[0].note == 24 && parsePattern ("99 -40")[1].note == -12, "clamped");
    CHECK (parsePattern (nullptr)[0].gate == false, "null text");
}

static void testPresets()
{
    const auto& specs = paramSpecs();
    CHECK ((int) specs.size() == NumParams, "param table size");
    for (int k = 0; k < NumParams; ++k)
        CHECK (specs[(size_t) k].def >= specs[(size_t) k].min && specs[(size_t) k].def <= specs[(size_t) k].max, "default in range: %s", specs[(size_t) k].id);
    for (auto& pr : getFactoryPresets())
    {
        float v[NumParams]; defaultValues (v);
        for (auto& kv : pr.values)
        {
            const int k = findParam (kv.first);
            CHECK (k >= 0, "%s: unknown param %s", pr.name, kv.first);
            if (k < 0) continue;
            CHECK (kv.second >= specs[(size_t) k].min && kv.second <= specs[(size_t) k].max, "%s: %s out of range", pr.name, kv.first);
            v[k] = kv.second;
        }
        Rig r; r.p = paramsFromValues (v); r.set();
        r.s.setPattern (parsePattern (pr.pattern != nullptr ? pr.pattern : defaultPatternText()));
        r.t.playing = true;
        r.s.noteOn (48, 0.9f);
        auto y = r.run (48000);
        r.s.noteOff (48);
        float mx = 0; bool finite = true;
        for (auto x : y) { if (! std::isfinite (x)) finite = false; mx = std::max (mx, std::fabs (x)); }
        CHECK (finite && mx < 4.f, "%s: finite %d peak %f", pr.name, (int) finite, mx);
        CHECK (rms (y) > 1e-3, "%s: makes sound (%f)", pr.name, rms (y));
    }
}

int main()
{
    const std::pair<const char*, std::function<void()>> tests[] = {
        { "filter models", testModels }, { "ladder vs analog", testLadderMatchesAnalog }, { "self-oscillation", testSelfOscillation },
        { "pitch and gate", testPitchAndGate }, { "glide", testGlide }, { "sequencer (host)", testSequencerHost },
        { "sequencer (key, slide)", testSequencerKeyAndSlide }, { "swing", testSwing }, { "accent", testAccent }, { "delay", testDelay },
        { "extremes", testStabilityExtremes }, { "odd blocks", testOddBlocks }, { "levels", testLevels }, { "patterns", testPatterns },
        { "presets", testPresets },
    };
    for (auto& t : tests) { std::printf ("%s\n", t.first); t.second(); }
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
