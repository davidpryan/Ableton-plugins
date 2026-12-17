// JUCE-free tests for the Riser and Impact engine. Exit code 0 = all passed.
#include "RiserEngine.h"
#include "FactoryPresets.h"
#include <cstdio>
#include <vector>

static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf("FAIL: %s:%d  %s  ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static const double SR = 48000.0;

static void render (ri::Engine& e, const ri::Params& p, int n, std::vector<float>& L, std::vector<float>& R)
{
    L.assign ((size_t) n, 0.f); R.assign ((size_t) n, 0.f);
    for (int i = 0; i < n; i += 256) e.process (L.data() + i, R.data() + i, std::min (256, n - i), p);
}
static float rms (const std::vector<float>& v, int a, int b)
{
    double s = 0; b = std::min (b, (int) v.size());
    for (int i = a; i < b; ++i) s += (double) v[(size_t) i] * v[(size_t) i];
    return (float) std::sqrt (s / std::max (1, b - a));
}
static bool finite (const std::vector<float>& v) { for (float x : v) if (! std::isfinite (x) || std::fabs (x) > 8.f) return false; return true; }

static void testRiserRises()
{
    ri::Engine e; e.prepare (SR);
    ri::Params p; p.mode = ri::Riser; p.lengthSec = 2.f;
    e.noteOn (60, 1.f, p);
    std::vector<float> L, R; render (e, p, 96000, L, R);
    const float a = rms (L, 4800, 14400), b = rms (L, 48000, 57600), c = rms (L, 80000, 90000);
    CHECK (a < b && b < c, "riser should grow: %f %f %f", a, b, c);
    CHECK (c > 0.01f, "riser too quiet: %f", c);
    CHECK (finite (L) && finite (R), "non-finite");
    CHECK (! e.isActive(), "voice should end");
}

static void testDownlifterFalls()
{
    ri::Engine e; e.prepare (SR);
    ri::Params p; p.mode = ri::Downlifter; p.lengthSec = 2.f;
    e.noteOn (60, 1.f, p);
    std::vector<float> L, R; render (e, p, 96000, L, R);
    const float a = rms (L, 4800, 14400), b = rms (L, 48000, 57600), c = rms (L, 80000, 90000);
    CHECK (a > b && b > c, "downlifter should fall: %f %f %f", a, b, c);
}

static void testImpact()
{
    ri::Engine e; e.prepare (SR);
    ri::Params p; p.mode = ri::Impact; p.lengthSec = 2.f;
    e.noteOn (60, 1.f, p);
    std::vector<float> L, R; render (e, p, 144000, L, R);
    const float early = rms (L, 0, 4800), late = rms (L, 72000, 96000);
    CHECK (early > 0.05f, "impact transient missing: %f", early);
    CHECK (late < early * 0.25f, "impact should decay: %f vs %f", early, late);
    CHECK (finite (L), "non-finite");
}

static void testBraamAndBuild()
{
    ri::Engine e; e.prepare (SR);
    ri::Params p; p.mode = ri::Braam; p.lengthSec = 2.f;
    e.noteOn (48, 1.f, p);
    std::vector<float> L, R; render (e, p, 96000, L, R);
    CHECK (rms (L, 2400, 12000) > 0.02f, "braam silent");
    CHECK (finite (L) && finite (R), "braam non-finite");

    p.mode = ri::Build; p.lengthSec = 1.f; p.decay = 1.f;
    e.reset(); e.noteOn (48, 1.f, p);
    render (e, p, 96000, L, R);
    const float pre = rms (L, 40000, 47000), hit = rms (L, 48000, 50000);
    CHECK (hit > pre, "build-up impact should land above the riser: %f vs %f", hit, pre);
    CHECK (finite (L), "build non-finite");
}

static void testNoteOffAndSteal()
{
    ri::Engine e; e.prepare (SR);
    ri::Params p; p.mode = ri::Riser; p.lengthSec = 10.f;
    e.noteOn (60, 1.f, p);
    std::vector<float> L, R; render (e, p, 9600, L, R);
    e.noteOff (60);
    render (e, p, 9600, L, R);   // 200 ms: release is 60 ms
    CHECK (! e.isActive(), "riser should stop on note off");
    for (int i = 0; i < 9; ++i) e.noteOn (40 + i, 1.f, p);   // more notes than voices
    render (e, p, 4800, L, R);
    CHECK (finite (L) && finite (R), "stealing produced bad audio");
    CHECK (e.isActive(), "voices should still be running");
}

static void testExtremesAllModes()
{
    for (int mode = 0; mode < ri::NumModes; ++mode)
    {
        ri::Engine e; e.prepare (44100.0);
        ri::Params p; p.mode = mode; p.lengthSec = 0.1f; p.decay = 0.1f;
        p.tension = 1.f; p.curve = 4.f; p.tone = 1.f; p.noise = 1.f; p.cutLo = 4000.f; p.cutHi = 20000.f;
        p.reso = 1.f; p.width = 1.f; p.drive = 1.f; p.detune = 1.f; p.sub = 1.f;
        std::vector<float> L, R;
        for (int note : { 0, 24, 60, 127 })
        {
            e.noteOn (note, 1.f, p);
            render (e, p, 20000, L, R);
            CHECK (finite (L) && finite (R), "mode %d note %d extreme params broke", mode, note);
        }
    }
}

static void testInputFx()
{
    ri::InputFx fx; fx.reset();
    std::vector<float> a (4800, 0.f), b;
    for (size_t i = 0; i < a.size(); ++i) a[i] = std::sin (0.05f * (float) i);
    b = a;
    fx.process (a.data(), nullptr, (int) a.size(), 0.9f, false, 1.f, SR);
    bool same = true; for (size_t i = 0; i < a.size(); ++i) if (a[i] != b[i]) same = false;
    CHECK (same, "input must pass untouched when no voice is active");
    // active, high sweep: a 100 Hz-ish tone should be strongly attenuated by the high-pass
    std::vector<float> lo (48000);
    for (size_t i = 0; i < lo.size(); ++i) lo[i] = std::sin (2.f * ri::kPi * 100.f * (float) i / 48000.f);
    auto ref = lo;
    fx.process (lo.data(), nullptr, (int) lo.size(), 0.95f, true, 1.f, SR);
    CHECK (rms (lo, 24000, 48000) < 0.3f * rms (ref, 24000, 48000), "high sweep should remove lows");
}

static void testPresets()
{
    auto& all = ri::getFactoryPresets();
    CHECK (all.size() >= 30, "need a healthy preset bank, have %d", (int) all.size());
    for (auto& pr : all)
    {
        CHECK (pr.mode >= 0 && pr.mode < ri::NumModes, "%s mode", pr.name);
        CHECK (pr.bars >= 0 && pr.bars <= 5, "%s bars", pr.name);
        CHECK (pr.cutLo >= 40.f && pr.cutHi <= 20000.f && pr.cutLo < pr.cutHi, "%s filter range", pr.name);
        CHECK (pr.curve >= 1.f && pr.curve <= 4.f, "%s curve", pr.name);
        CHECK (pr.length >= 0.1f && pr.length <= 32.f && pr.decay >= 0.1f && pr.decay <= 10.f, "%s times", pr.name);
        CHECK (pr.output >= -24.f && pr.output <= 12.f, "%s output", pr.name);
        // every preset must render sanely
        ri::Engine e; e.prepare (SR);
        ri::Params p; p.mode = pr.mode; p.lengthSec = std::min (pr.length, 1.f); p.tension = pr.tension; p.curve = pr.curve;
        p.tone = pr.tone; p.noise = pr.noise; p.cutLo = pr.cutLo; p.cutHi = pr.cutHi; p.reso = pr.reso; p.width = pr.width;
        p.drive = pr.drive; p.detune = pr.detune; p.sub = pr.sub; p.decay = std::min (pr.decay, 1.f);
        e.noteOn (60, 1.f, p);
        std::vector<float> L, R; render (e, p, 72000, L, R);
        CHECK (finite (L) && finite (R), "preset %s non-finite", pr.name);
        if (pr.noise > 0.f || pr.tone > 0.f)
            CHECK (rms (L, 0, 72000) > 1e-4f, "preset %s is silent", pr.name);
    }
}

int main()
{
    testRiserRises(); testDownlifterFalls(); testImpact(); testBraamAndBuild();
    testNoteOffAndSteal(); testExtremesAllModes(); testInputFx(); testPresets();
    if (failures == 0) std::printf ("All tests passed.\n");
    return failures == 0 ? 0 : 1;
}
