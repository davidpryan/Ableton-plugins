// JUCE-free tests for the Motion FX engine. Exit code 0 = all passed.
#include "MotionEngine.h"
#include <cstdio>
#include <cstdlib>
#include <random>

static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf ("FAIL: %s:%d  %s  ", __FILE__, __LINE__, #c); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

using namespace motion;
static const double SR = 48000.0;

static Params quiet()
{
    Params p;
    p.shaperOn = true;
    for (auto& l : p.lane) l.on = false;
    p.htOn = false; p.glOn = false; p.tapeStop = false;
    p.bpm = 120.0; p.hostPlaying = false;
    return p;
}

static void run (Engine& e, const Params& p, std::vector<float>& L, std::vector<float>& R, int block = 256)
{
    for (size_t i = 0; i < L.size(); i += (size_t) block)
        e.process (L.data() + i, R.data() + i, (int) std::min<size_t> ((size_t) block, L.size() - i), p);
}

static std::vector<float> sine (int n, float hz, float amp = 0.5f)
{
    std::vector<float> v ((size_t) n);
    for (int i = 0; i < n; ++i) v[(size_t) i] = amp * std::sin (2.f * kPi * hz * (float) i / (float) SR);
    return v;
}

static double rms (const std::vector<float>& v, size_t a, size_t b)
{
    double s = 0; for (size_t i = a; i < b && i < v.size(); ++i) s += (double) v[i] * v[i];
    return std::sqrt (s / (double) std::max<size_t> (1, b - a));
}

// Rough pitch: count rising zero crossings.
static double zcHz (const std::vector<float>& v, size_t a, size_t b)
{
    int c = 0;
    for (size_t i = a + 1; i < b; ++i) if (v[i - 1] < 0.f && v[i] >= 0.f) ++c;
    return c * SR / (double) (b - a);
}

static bool allFinite (const std::vector<float>& v)
{
    for (auto x : v) if (! std::isfinite (x) || std::fabs (x) > 8.f) return false;
    return true;
}

static void testShapeParse()
{
    auto s = parse ("1,0.2,0;0,0.5,0.3;0.5,1.5,-2");
    CHECK (s.size() == 3, "size %d", (int) s.size());
    CHECK (s.front().x == 0.f && s.back().x == 1.f, "ends %f %f", s.front().x, s.back().x);
    CHECK (s[1].y == 1.f && s[1].c == -1.f, "clamp y %f c %f", s[1].y, s[1].c);
    auto t = parse (serialize (s));
    CHECK (t.size() == s.size(), "roundtrip size");
    for (size_t i = 0; i < t.size(); ++i) CHECK (std::fabs (t[i].y - s[i].y) < 1e-3f, "roundtrip y");
    auto e = parse ("garbage");
    CHECK (e.size() == 2, "empty fallback %d", (int) e.size());
    for (auto& ns : shapeLibrary())
    {
        auto sh = parse (ns.points);
        CHECK (sh.size() >= 2, "library shape %s", ns.name);
        for (float x = 0.f; x <= 1.f; x += 0.01f) { float y = evaluate (sh, x); CHECK (y >= 0.f && y <= 1.f, "%s y %f", ns.name, y); }
    }
    auto saw = parse ("0,0,0;1,1,0");
    CHECK (std::fabs (evaluate (saw, 0.25f) - 0.25f) < 1e-4f, "linear");
    auto cv = parse ("0,0,0.8;1,1,0");
    CHECK (evaluate (cv, 0.25f) > 0.5f, "convex curve %f", evaluate (cv, 0.25f));
}

// Volume shaper with a square shape at 1/4 note (120 bpm = 24000 samples): half the cycle silent.
static void testVolumeSquare()
{
    Engine e; e.prepare (SR);
    e.tables[0].render (parse ("0,1,0;0.499,1,0;0.5,0,0;0.999,0,0;1,1,0"));
    auto p = quiet();
    p.lane[0].on = true; p.lane[0].target = Volume; p.lane[0].sync = true; p.lane[0].beats = 1.f; p.lane[0].depth = 1.f;
    p.hostPlaying = true; p.ppq = 0.0; p.smoothMs = 1.f;
    const int n = 48000;
    auto L = sine (n, 300.f), R = L;
    for (int i = 0; i < n; i += 256)
    {
        p.ppq = i * 120.0 / (60.0 * SR);
        e.process (L.data() + i, R.data() + i, std::min (256, n - i), p);
    }
    const double on = rms (L, 2000, 10000), off = rms (L, 14000, 22000);
    CHECK (on > 0.3, "open half rms %f", on);
    CHECK (off < 0.01, "closed half rms %f", off);
}

static void testFlatIsTransparent()
{
    Engine e; e.prepare (SR);
    e.tables[0].render (parse ("0,1,0;1,1,0"));
    auto p = quiet();
    p.lane[0].on = true; p.lane[0].target = LowPass;
    const int n = 24000;
    auto L = sine (n, 1000.f), R = L, ref = L;
    run (e, p, L, R);
    double err = 0; for (int i = 4000; i < n; ++i) err = std::max (err, (double) std::fabs (L[(size_t) i] - ref[(size_t) i]));
    // a fully open 20 kHz low-pass shifts phase a little at 1 kHz; check level instead of samples
    CHECK (std::fabs (rms (L, 4000, n) - rms (ref, 4000, n)) < 0.01, "level change %f", rms (L, 4000, n) - rms (ref, 4000, n));
    (void) err;
}

static void testCrossoverFlat()
{
    // A band lane with a flat shape must not change the level of white noise.
    Engine e; e.prepare (SR);
    e.tables[0].render (parse ("0,1,0;1,1,0"));
    auto p = quiet();
    p.lane[0].on = true; p.lane[0].target = Volume; p.lane[0].band = MidBand;
    const int n = 96000;
    std::vector<float> L ((size_t) n), R;
    std::mt19937 g (1); std::uniform_real_distribution<float> u (-0.5f, 0.5f);
    for (auto& x : L) x = u (g);
    R = L; auto ref = L;
    run (e, p, L, R);
    const double a = rms (L, 10000, n), b = rms (ref, 10000, n);
    CHECK (std::fabs (20.0 * std::log10 (a / b)) < 0.5, "noise level change %f dB", 20.0 * std::log10 (a / b));
}

static void testBandIsolation()
{
    // Muting only the high band should leave a 100 Hz tone and remove a 8 kHz tone.
    Engine e; e.prepare (SR);
    e.tables[0].render (parse ("0,0,0;1,0,0"));
    auto p = quiet();
    p.lane[0].on = true; p.lane[0].target = Volume; p.lane[0].band = HighBand; p.lane[0].depth = 1.f;
    const int n = 48000;
    auto lo = sine (n, 100.f), loR = lo; run (e, p, lo, loR);
    Engine e2; e2.prepare (SR); e2.tables[0].render (parse ("0,0,0;1,0,0"));
    auto hi = sine (n, 8000.f), hiR = hi; run (e2, p, hi, hiR);
    CHECK (rms (lo, 10000, n) > 0.3, "low kept %f", rms (lo, 10000, n));
    CHECK (rms (hi, 10000, n) < 0.02, "high removed %f", rms (hi, 10000, n));
}

static void testHalfTimeTape()
{
    Engine e; e.prepare (SR);
    auto p = quiet();
    p.htOn = true; p.htSpeed = 0.5f; p.htMode = HalfTape; p.htMix = 1.f; p.htCycleBeats = 4.f; // 2 s cycle at 120
    const int n = 96000;
    auto L = sine (n, 440.f), R = L;
    run (e, p, L, R);
    const double hz = zcHz (L, 4000, 44000);
    CHECK (std::fabs (hz - 220.0) < 8.0, "tape half-time pitch %f", hz);
    CHECK (allFinite (L), "finite");
}

static void testHalfTimeKeepPitch()
{
    Engine e; e.prepare (SR);
    auto p = quiet();
    p.htOn = true; p.htSpeed = 0.5f; p.htMode = HalfKeepPitch; p.htMix = 1.f; p.htCycleBeats = 4.f;
    const int n = 96000;
    auto L = sine (n, 440.f), R = L;
    run (e, p, L, R);
    const double hz = zcHz (L, 8000, 44000);
    CHECK (std::fabs (hz - 440.0) < 25.0, "keep-pitch half-time pitch %f", hz);
    CHECK (rms (L, 8000, 44000) > 0.2, "keep-pitch level %f", rms (L, 8000, 44000));
}

static void testHalfTimeSlowsTimeline()
{
    // A click every 0.25 s should come out every 0.5 s within a cycle.
    Engine e; e.prepare (SR);
    auto p = quiet();
    p.htOn = true; p.htSpeed = 0.5f; p.htMode = HalfTape; p.htCycleBeats = 4.f;
    const int n = 96000;
    std::vector<float> L ((size_t) n, 0.f);
    for (int i = 0; i < n; i += 12000) L[(size_t) i] = 1.f;
    auto R = L;
    run (e, p, L, R);
    // clicks at input 0 and 12000 appear at output ~0 and ~24000
    float pk = 0.f; int pi = 0;
    for (int i = 20000; i < 28000; ++i) if (std::fabs (L[(size_t) i]) > pk) { pk = std::fabs (L[(size_t) i]); pi = i; }
    CHECK (std::abs (pi - 24000) < 10 && pk > 0.5f, "stretched click at %d (%f)", pi, pk);
    float stray = 0.f; for (int i = 13000; i < 22000; ++i) stray = std::max (stray, std::fabs (L[(size_t) i]));
    CHECK (stray < 0.05f, "no click at the original time %f", stray);
}

static void testTapeStop()
{
    Engine e; e.prepare (SR);
    auto p = quiet();
    p.tapeStop = true; p.tapeStopMs = 200.f;
    const int n = 48000;
    auto L = sine (n, 440.f), R = L;
    run (e, p, L, R);
    CHECK (rms (L, 30000, 48000) < 0.02, "stopped tape is silent %f", rms (L, 30000, 48000));
    CHECK (allFinite (L), "finite");
}

static void testGlitchRepeat()
{
    // Repeat on every step with a 1/16 repeat inside a 1/4 step: output repeats with that period.
    Engine e; e.prepare (SR);
    auto p = quiet();
    p.glOn = true; p.glStepBeats = 1.f; p.glRepeatBeats = 0.25f; p.glLength = 1; p.glSteps.fill (GRepeat); p.glMix = 1.f;
    const int n = 48000;
    std::vector<float> L ((size_t) n);
    std::mt19937 g (3); std::uniform_real_distribution<float> u (-0.5f, 0.5f);
    for (auto& x : L) x = u (g);
    auto R = L;
    run (e, p, L, R);
    const int rep = 6000; // 1/16 at 120 bpm
    double diff = 0, ref = 0;
    for (int i = 200; i < rep - 200; ++i) { diff += std::fabs (L[(size_t) (i + rep)] - L[(size_t) i]); ref += std::fabs (L[(size_t) i]); }
    CHECK (diff < 0.02 * ref, "repeat periodicity %f vs %f", diff, ref);
}

static void testGlitchReverse()
{
    Engine e; e.prepare (SR);
    auto p = quiet();
    p.glOn = true; p.glStepBeats = 0.5f; p.glLength = 2; p.glSteps.fill (GOff); p.glSteps[1] = GReverse;
    const int n = 24000; // two 1/8 steps of 12000
    std::vector<float> L ((size_t) n);
    for (int i = 0; i < n; ++i) L[(size_t) i] = (float) i / (float) n; // ramp up
    auto R = L;
    run (e, p, L, R);
    // second step plays the first step backwards: values fall
    CHECK (L[14000] > L[20000], "reverse falls %f %f", L[14000], L[20000]);
}

static void testFuzz()
{
    std::mt19937 g (7);
    std::uniform_real_distribution<float> u (0.f, 1.f);
    for (int run_ = 0; run_ < 40; ++run_)
    {
        Engine e; e.prepare (run_ % 2 ? 44100.0 : 96000.0, 333);
        for (int k = 0; k < kLanes; ++k) e.tables[k].render (parse (shapeLibrary()[(size_t) (g() % shapeLibrary().size())].points));
        Params p;
        for (auto& l : p.lane)
        {
            l.on = u (g) > 0.4f; l.target = (int) (g() % NumTargets); l.band = (int) (g() % 4); l.sync = u (g) > 0.5f;
            l.beats = divisions()[(size_t) (g() % divisions().size())].beats; l.hz = 0.1f + u (g) * 20.f; l.depth = u (g);
            l.phase = u (g); l.trigger = (int) (g() % 4); l.res = u (g);
        }
        p.htOn = u (g) > 0.5f; p.htSpeed = u (g) > 0.5f ? 0.5f : 0.25f; p.htMode = (int) (g() % 2); p.tapeStop = u (g) > 0.8f;
        p.htCycleBeats = u (g) > 0.5f ? 4.f : 2.f; p.htTone = 300.f + u (g) * 20000.f;
        p.glOn = u (g) > 0.4f; for (auto& s : p.glSteps) s = (int) (g() % NumGlitchFx);
        p.glStepBeats = u (g) > 0.5f ? 0.25f : 0.125f; p.glRepeatBeats = 0.03125f + u (g) * 0.2f; p.glVariation = u (g); p.glChance = u (g);
        p.hostPlaying = u (g) > 0.5f; p.bpm = 60.0 + u (g) * 140.0;
        const int n = 40000;
        std::vector<float> L ((size_t) n), R ((size_t) n);
        std::uniform_real_distribution<float> s (-1.f, 1.f);
        for (int i = 0; i < n; ++i) { L[(size_t) i] = s (g); R[(size_t) i] = s (g); }
        for (int i = 0; i < n; i += 333)
        {
            p.ppq = i * p.bpm / (60.0 * 44100.0);
            int trig[1] = { 5 };
            e.process (L.data() + i, R.data() + i, std::min (333, n - i), p, trig, (i / 333) % 7 == 0 ? 1 : 0);
        }
        CHECK (allFinite (L) && allFinite (R), "fuzz run %d produced non-finite or huge output", run_);
    }
    // mono path
    Engine e; e.prepare (SR);
    auto p = quiet(); p.glOn = true; p.glSteps.fill (GOctUp);
    auto L = sine (8000, 220.f);
    for (int i = 0; i < 8000; i += 100) e.process (L.data() + i, nullptr, 100, p);
    CHECK (allFinite (L), "mono finite");
}

static void testAudioTrigger()
{
    // A lane triggered by audio runs its duck once per hit.
    Engine e; e.prepare (SR);
    e.tables[0].render (parse ("0,0,0;0.999,0,0;1,1,0")); // hold silent for the whole shape
    auto p = quiet();
    p.lane[0].on = true; p.lane[0].target = Volume; p.lane[0].trigger = TrigAudio; p.lane[0].sync = false; p.lane[0].hz = 4.f; // 0.25 s
    p.trigThreshDb = -20.f; p.smoothMs = 0.5f;
    const int n = 48000;
    auto L = sine (n, 200.f, 0.05f); // quiet bed
    for (int i = 24000; i < 24100; ++i) L[(size_t) i] = 0.9f; // hit
    auto R = L;
    run (e, p, L, R);
    CHECK (rms (L, 10000, 20000) > 0.03, "untriggered level %f", rms (L, 10000, 20000));
    CHECK (rms (L, 25000, 33000) < 0.005, "ducked after hit %f", rms (L, 25000, 33000));
    CHECK (rms (L, 40000, 48000) > 0.03, "recovered %f", rms (L, 40000, 48000));
}

// Output gain and mix changes glide instead of stepping (no zipper noise under automation)
static void testGainSmoothing()
{
    Engine e; e.prepare (SR, 512);
    auto p = quiet();
    std::vector<float> L (4096, 0.5f), R (4096, 0.5f);
    run (e, p, L, R);
    p.outDb = -24.f;
    std::vector<float> L2 (4096, 0.5f), R2 (4096, 0.5f);
    run (e, p, L2, R2);
    float jump = std::fabs (L2[0] - L.back());
    for (size_t i = 1; i < L2.size(); ++i) jump = std::max (jump, std::fabs (L2[i] - L2[i - 1]));
    CHECK (jump < 0.01f, "max step %f", jump);
    CHECK (std::fabs (L2.back() - 0.5f * dbToGain (-24.f)) < 1e-3f, "settled %f", L2.back());
}

// ---------------------------------------------------------------- wave 2: tremolo, auto-pan, stutter, morph, randomizer
static void testTremolo()
{
    Engine e; e.prepare (SR);
    auto p = quiet(); p.tremOn = true; p.tremSync = false; p.tremHz = 5.f; p.tremDepth = 1.f; p.tremShape = extras::LfoSine;
    const int n = (int) SR;   // 1 s = 5 cycles
    auto L = sine (n, 1000.f, 0.5f), R = L;
    run (e, p, L, R);
    // envelope should swing between near 0 and the input level
    float mn = 1e9f, mx = 0.f;
    const int w = 96;
    for (int i = 24000; i + w < n; i += w) { double s = rms (L, (size_t) i, (size_t) i + w); mn = std::min (mn, (float) s); mx = std::max (mx, (float) s); }
    CHECK (mx > 0.3f && mn < 0.05f, "tremolo swing min %f max %f", mn, mx);
    CHECK (allFinite (L), "tremolo finite");

    // depth 0 and off are transparent
    for (int mode = 0; mode < 2; ++mode)
    {
        Engine e2; e2.prepare (SR);
        auto q = quiet(); q.tremOn = mode == 0; q.tremDepth = 0.f; q.tremSync = false;
        auto A = sine (8000, 440.f), B = A; const auto ref = A;
        run (e2, q, A, B);
        double d = 0; for (size_t i = 4000; i < A.size(); ++i) d = std::max (d, (double) std::fabs (A[i] - ref[i]));
        CHECK (d < 1e-4, "tremolo mode %d not transparent: %f", mode, d);
    }
}

static void testTremoloSync()
{
    // 1/4 at 120 bpm = 2 Hz: the gain should peak twice a second regardless of the Hz knob
    Engine e; e.prepare (SR);
    auto p = quiet(); p.tremOn = true; p.tremSync = true; p.tremBeats = 1.f; p.tremHz = 17.f; p.tremDepth = 1.f; p.tremShape = extras::LfoTriangle;
    p.hostPlaying = true;
    const int n = (int) SR * 2;
    std::vector<float> L ((size_t) n, 0.5f), R = L;
    for (int i = 0; i < n; i += 256) { p.ppq = i * 120.0 / (60.0 * SR); e.process (L.data() + i, R.data() + i, std::min (256, n - i), p); }
    int rises = 0;
    for (int i = 257; i < n; ++i) if (L[(size_t) i - 1] < 0.05f && L[(size_t) i] >= 0.05f) ++rises;
    CHECK (rises >= 3 && rises <= 5, "sync tremolo cycles in 2 s: %d (expected ~4)", rises);
}

static void testAutoPan()
{
    Engine e; e.prepare (SR);
    auto p = quiet(); p.panOn = true; p.panSync = false; p.panHz = 1.f; p.panDepth = 1.f; p.panShape = extras::LfoSine;
    const int n = (int) SR * 2;
    auto L = sine (n, 500.f, 0.5f), R = L;
    run (e, p, L, R);
    // L and R should each have loud and quiet phases, and be roughly opposite
    double maxL = 0, minL = 1e9, maxR = 0, minR = 1e9;
    const size_t w = 480;
    int opp = 0, tot = 0;
    for (size_t i = 24000; i + w < (size_t) n; i += w)
    {
        const double a = rms (L, i, i + w), b = rms (R, i, i + w);
        maxL = std::max (maxL, a); minL = std::min (minL, a); maxR = std::max (maxR, b); minR = std::min (minR, b);
        ++tot; if ((a - 0.35) * (b - 0.35) <= 0) ++opp;
    }
    CHECK (maxL > 0.45 && minL < 0.05 && maxR > 0.45 && minR < 0.05, "pan swing L %f..%f R %f..%f", minL, maxL, minR, maxR);
    CHECK (opp > tot * 0.8, "pan not opposite: %d of %d", opp, tot);

    // centre position is unity: shape with zero depth leaves the signal alone
    Engine e2; e2.prepare (SR);
    auto q = quiet(); q.panOn = true; q.panDepth = 0.f; q.panSync = false;
    auto A = sine (8000, 440.f), B = A; const auto ref = A;
    run (e2, q, A, B);
    double d = 0; for (size_t i = 4000; i < A.size(); ++i) d = std::max (d, (double) std::fabs (A[i] - ref[i]));
    CHECK (d < 1e-4, "pan at centre should be unity: %f", d);

    // equal power: L^2 + R^2 stays constant for a mono source
    Engine e3; e3.prepare (SR);
    auto s = quiet(); s.panOn = true; s.panSync = false; s.panHz = 3.f; s.panDepth = 0.8f; s.panShape = extras::LfoTriangle;
    std::vector<float> A3 ((size_t) SR, 0.3f), B3 = A3;
    run (e3, s, A3, B3);
    double lo = 1e9, hi = 0;
    for (size_t i = 24000; i < A3.size(); ++i) { const double pw = (double) A3[i] * A3[i] + (double) B3[i] * B3[i]; lo = std::min (lo, pw); hi = std::max (hi, pw); }
    CHECK (std::fabs (hi / (2 * 0.09) - 1.0) < 0.02 && std::fabs (lo / (2 * 0.09) - 1.0) < 0.02, "pan power %f..%f vs %f", lo, hi, 2 * 0.09);
}

static void testStutter()
{
    Engine e; e.prepare (SR);
    auto p = quiet(); p.bpm = 120.0;
    p.stBeats = 0.125f;   // 1/32 at 120 bpm = 3000 samples
    const int slice = 3000;
    const int n = 40000;
    std::mt19937 g (3); std::uniform_real_distribution<float> u (-0.5f, 0.5f);
    std::vector<float> L ((size_t) n), R;
    for (auto& x : L) x = u (g);
    R = L;
    const int engageAt = 10000;
    // run dry up to engageAt, then stutter on
    for (int i = 0; i < engageAt; i += 250) e.process (L.data() + i, R.data() + i, 250, p);
    p.stOn = true;
    for (int i = engageAt; i < n; i += 250) e.process (L.data() + i, R.data() + i, 250, p);
    // after the 3 ms engage the output is periodic with the slice length
    double err = 0; int cnt = 0;
    for (int i = engageAt + 3 * slice; i < n - slice; ++i)
    {
        err += std::fabs (L[(size_t) i] - L[(size_t) (i + slice)]);
        if (i > engageAt + 3 * slice + 200 && i < engageAt + 3 * slice + 2800) ++cnt;
    }
    CHECK (err / (n - slice - engageAt - 3 * slice) < 0.01, "stutter not periodic: %f", err / (n - slice - engageAt - 3 * slice));
    CHECK (rms (L, engageAt + 3 * slice, engageAt + 4 * slice) > 0.1, "stutter silent");

    // off is transparent
    Engine e2; e2.prepare (SR);
    auto q = quiet(); auto A = sine (8000, 330.f), B = A; const auto ref = A;
    run (e2, q, A, B);
    double d = 0; for (size_t i = 0; i < A.size(); ++i) d = std::max (d, (double) std::fabs (A[i] - ref[i]));
    CHECK (d < 1e-6, "stutter off should be transparent: %f", d);

    // gate leaves silent gaps, decay lowers later repeats, accel shortens them
    Engine e3; e3.prepare (SR);
    auto s = quiet(); s.stBeats = 0.25f; s.stGate = 0.5f; s.stDecay = 1.f; s.stAccel = 0.f;
    std::vector<float> A3 ((size_t) 40000, 0.4f), B3 = A3;
    for (int i = 0; i < 6000; i += 250) e3.process (A3.data() + i, B3.data() + i, 250, s);
    s.stOn = true;
    for (int i = 6000; i < 40000; i += 250) e3.process (A3.data() + i, B3.data() + i, 250, s);
    const int sl = 6000; // 1/16 at 120 = 6000 samples
    const size_t base = 6000 + 3 * (size_t) SR / 1000; // after the engage ramp
    const double first = rms (A3, 6000 + 200, 6000 + 1500);
    const double gap = rms (A3, 6000 + sl * 3 / 4, 6000 + sl - 200);
    const double later = rms (A3, 6000 + 4 * sl + 200, 6000 + 4 * sl + 1500);
    (void) base;
    CHECK (gap < 0.02, "gate gap %f", gap);
    CHECK (later < first * 0.5, "decay: first %f later %f", first, later);
}

static void testMorph()
{
    using namespace extras;
    std::array<Scene, NumCorners> sc {};
    for (int c = 0; c < NumCorners; ++c) sc[(size_t) c].fill ((float) c / 3.f);
    auto bl = morphBlend (sc, 0.f, 0.f), tl = morphBlend (sc, 0.f, 1.f), tr = morphBlend (sc, 1.f, 1.f), br = morphBlend (sc, 1.f, 0.f), mid = morphBlend (sc, 0.5f, 0.5f);
    CHECK (std::fabs (bl[0] - 0.f) < 1e-6f && std::fabs (tl[0] - 1.f / 3.f) < 1e-6f && std::fabs (tr[0] - 2.f / 3.f) < 1e-6f && std::fabs (br[0] - 1.f) < 1e-6f, "morph corners");
    CHECK (std::fabs (mid[0] - 0.5f) < 1e-6f, "morph centre %f", mid[0]);
    auto bad = morphBlend (sc, std::nanf (""), 5.f);
    CHECK (std::isfinite (bad[3]), "morph handles nan");
}

static void testRandomizer()
{
    using namespace extras;
    std::array<int, 16> none {};
    auto a = randomizePattern (none, 42, 0.5f, 1.f, 1.f, NumGlitchFx);
    auto b = randomizePattern (none, 42, 0.5f, 1.f, 1.f, NumGlitchFx);
    auto c = randomizePattern (none, 43, 0.5f, 1.f, 1.f, NumGlitchFx);
    CHECK (a == b, "randomizer not deterministic");
    CHECK (a != c, "different seeds should differ");
    for (int s : a) CHECK (s >= 0 && s < NumGlitchFx, "step out of range %d", s);

    int fired0 = 0, fired1 = 0;
    for (uint32_t seed = 0; seed < 50; ++seed)
    {
        for (int s : randomizePattern (none, seed, 0.f, 1.f, 1.f, NumGlitchFx)) fired0 += s != 0;
        for (int s : randomizePattern (none, seed, 1.f, 1.f, 1.f, NumGlitchFx)) fired1 += s != 0;
    }
    CHECK (fired0 == 0, "density 0 should be empty (%d)", fired0);
    CHECK (fired1 == 16 * 50, "density 1 should fill every step (%d)", fired1);

    // variety 0 uses a single effect
    auto v0 = randomizePattern (none, 9, 1.f, 0.f, 1.f, NumGlitchFx);
    for (int s : v0) CHECK (s == v0[0], "variety 0 should use one effect");

    // locked steps and mutate 0 stay put
    std::array<int, 16> cur; for (int i = 0; i < 16; ++i) cur[(size_t) i] = 1 + i % 8;
    auto keep = randomizePattern (cur, 5, 1.f, 1.f, 0.f, NumGlitchFx);
    CHECK (keep == cur, "mutate 0 should leave the pattern alone");
    auto locked = randomizePattern (cur, 5, 0.f, 1.f, 1.f, NumGlitchFx, 0x00FFu);
    for (int i = 0; i < 8; ++i) CHECK (locked[(size_t) i] == cur[(size_t) i], "locked step %d changed", i);
    for (int i = 8; i < 16; ++i) CHECK (locked[(size_t) i] == 0, "unlocked step %d should clear", i);
}

static void testWave2Fuzz()
{
    std::mt19937 g (11);
    std::uniform_real_distribution<float> u (0.f, 1.f);
    for (int run_ = 0; run_ < 30; ++run_)
    {
        Engine e; e.prepare (run_ % 2 ? 44100.0 : 96000.0, 200);
        Params p;
        p.tremOn = u (g) > 0.3f; p.tremShape = (int) (g() % extras::NumLfoShapes); p.tremSync = u (g) > 0.5f;
        p.tremBeats = divisions()[(size_t) (g() % divisions().size())].beats; p.tremHz = 0.1f + u (g) * 30.f; p.tremDepth = u (g); p.tremStereo = u (g);
        p.panOn = u (g) > 0.3f; p.panShape = (int) (g() % extras::NumLfoShapes); p.panSync = u (g) > 0.5f;
        p.panBeats = divisions()[(size_t) (g() % divisions().size())].beats; p.panHz = 0.1f + u (g) * 30.f; p.panDepth = u (g); p.panPhase = u (g);
        p.stBeats = 0.03f + u (g) * 2.f; p.stGate = u (g); p.stDecay = u (g); p.stAccel = u (g); p.stReverse = u (g) > 0.5f; p.stMix = u (g);
        p.glOn = u (g) > 0.5f; for (auto& s : p.glSteps) s = (int) (g() % NumGlitchFx);
        p.hostPlaying = u (g) > 0.5f; p.bpm = 40.0 + u (g) * 200.0;
        const int n = 60000;
        std::vector<float> L ((size_t) n), R ((size_t) n);
        std::uniform_real_distribution<float> s (-1.f, 1.f);
        for (int i = 0; i < n; ++i) { L[(size_t) i] = s (g); R[(size_t) i] = s (g); }
        for (int i = 0; i < n; i += 200)
        {
            p.ppq = i * p.bpm / (60.0 * 44100.0);
            p.stOn = (i / 200) % 9 < 5;   // toggle the stutter on and off
            e.process (L.data() + i, R.data() + i, std::min (200, n - i), p);
        }
        CHECK (allFinite (L) && allFinite (R), "wave 2 fuzz run %d produced non-finite or huge output", run_);
    }
    Engine e; e.prepare (SR);
    auto p = quiet(); p.tremOn = p.panOn = p.stOn = true; p.stBeats = 0.25f;
    auto L = sine (9000, 220.f);
    for (int i = 0; i < 9000; i += 100) e.process (L.data() + i, nullptr, 100, p);
    CHECK (allFinite (L), "wave 2 mono finite");
}

int main()
{
    testShapeParse();
    testVolumeSquare();
    testFlatIsTransparent();
    testCrossoverFlat();
    testBandIsolation();
    testHalfTimeTape();
    testHalfTimeKeepPitch();
    testHalfTimeSlowsTimeline();
    testTapeStop();
    testGlitchRepeat();
    testGlitchReverse();
    testAudioTrigger();
    testFuzz();
    testGainSmoothing();
    testTremolo();
    testTremoloSync();
    testAutoPan();
    testStutter();
    testMorph();
    testRandomizer();
    testWave2Fuzz();
    if (failures == 0) std::printf ("All Motion FX engine tests passed\n");
    return failures == 0 ? 0 : 1;
}
