// JUCE-free tests for the Ear Gym engine. Exit code 0 = all passed.
#include "EarGymEngine.h"
#include <cstdio>
#include <map>
#include <set>

using namespace eargym;
static int failures = 0;
#define CHECK(c, ...) do { if (!(c)) { ++failures; std::printf("FAIL: %s:%d  %s  ", __FILE__, __LINE__, #c); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)
static const double SR = 48000.0;

static void testChoices()
{
    for (int ex = 0; ex < NumExercises; ++ex)
    {
        int prev = 0;
        for (int lv = 1; lv <= MaxLevel; ++lv)
        {
            auto c = activeChoices (ex, lv);
            CHECK ((int) c.size() == choiceCount (ex, lv), "ex %d lv %d", ex, lv);
            CHECK ((int) c.size() >= prev, "choices shrink ex %d lv %d", ex, lv);
            CHECK (std::is_sorted (c.begin(), c.end()), "sorted");
            prev = (int) c.size();
        }
    }
    CHECK (activeChoices (Intervals, 5).size() == 12, "all intervals at max level");
}

static void testQuestions()
{
    Trainer t (7);
    for (int ex = 0; ex < NumExercises; ++ex)
        for (int lv = 1; lv <= MaxLevel; ++lv)
        {
            auto allowed = activeChoices (ex, lv); std::set<int> seen;
            for (int i = 0; i < 400; ++i)
            {
                auto q = t.make (ex, lv, 3);
                CHECK (std::find (allowed.begin(), allowed.end(), q.answer) != allowed.end(), "answer %d not allowed ex %d lv %d", q.answer, ex, lv);
                seen.insert (q.answer);
                if (ex == Timing) CHECK ((q.answer == 1) == (q.offsetMs == 0.f), "timing offset/answer mismatch");
                if (ex == EqFreq) CHECK (std::fabs (q.gainDb) == eqGainForLevel (lv), "eq gain");
            }
            CHECK (seen.size() == allowed.size(), "ex %d lv %d only %zu of %zu answers appear", ex, lv, seen.size(), allowed.size());
        }
}

static void testProgress()
{
    Trainer t;
    int ups = 0;
    for (int i = 0; i < 8; ++i) ups += t.record (Intervals, 7, true, true);
    CHECK (ups == 1 && t.stats[Intervals].level == 2, "level up after 8 right (level %d)", t.stats[Intervals].level);
    for (int i = 0; i < 8; ++i) t.record (Intervals, 4, false, true);
    CHECK (t.stats[Intervals].level == 1, "level down after misses");
    Trainer m; for (int i = 0; i < 20; ++i) m.record (Chords, 1, true, false);
    CHECK (m.stats[Chords].level == 1, "manual mode never changes level");
    CHECK (m.stats[Chords].best == 20 && m.stats[Chords].streak == 20, "streak");
    m.record (Chords, 1, false, false); CHECK (m.stats[Chords].streak == 0 && m.stats[Chords].best == 20, "streak reset");
    auto s = t.serialize(); Trainer u; CHECK (u.deserialize (s), "deserialize");
    CHECK (u.serialize() == s, "round trip");
    CHECK (! u.deserialize ("garbage"), "reject garbage");
    CHECK (! u.deserialize ("EG1 1 2 3"), "reject truncated");
    CHECK (u.serialize() == s, "failed parse leaves state alone");
}

static void testIntervalEvents()
{
    Question q; q.valid = true; q.ex = Intervals; q.rootMidi = 60; q.answer = 7; q.dir = 0;
    EventList ev; int64_t ll;
    int n = buildEvents (q, false, SR, ev, ll);
    CHECK (n == 2, "n=%d", n);
    CHECK (std::fabs (ev[1].freq / ev[0].freq - std::pow (2.f, 7.f / 12.f)) < 1e-3f, "P5 ratio");
    q.dir = 1; n = buildEvents (q, false, SR, ev, ll);
    CHECK (ev[0].freq > ev[1].freq, "descending");
    q.dir = 2; n = buildEvents (q, false, SR, ev, ll);
    CHECK (ev[0].at == 0 && ev[1].at == 0, "harmonic simultaneous");
    n = buildEvents (q, true, SR, ev, ll); CHECK (n == 1, "reference is one note");
}

static void testChordEvents()
{
    Question q; q.valid = true; q.ex = Chords; q.rootMidi = 48; q.answer = 4; // dom7
    EventList ev; int64_t ll;
    int n = buildEvents (q, false, SR, ev, ll);
    CHECK (n == 8, "dom7 block+arp = 8 events, got %d", n);
    q.answer = 0; n = buildEvents (q, false, SR, ev, ll); CHECK (n == 6, "triad = 6 events, got %d", n);
    q.answer = 1; q.inversion = 1; n = buildEvents (q, false, SR, ev, ll);
    float lo = 1e9f; for (int i = 0; i < n; ++i) lo = std::min (lo, ev[(size_t) i].freq);
    CHECK (lo > midiToHz (48.f) * 1.1f, "inversion moves the root up");
}

static void testTimingEvents()
{
    for (float off : { -35.f, 0.f, 35.f })
    {
        Question q; q.valid = true; q.ex = Timing; q.bpm = 120.f; q.offsetMs = off; q.answer = off < 0 ? 0 : off > 0 ? 2 : 1;
        EventList ev; int64_t ll; int n = buildEvents (q, false, SR, ev, ll);
        int64_t at = -1; for (int i = 0; i < n; ++i) if (ev[(size_t) i].tag == 1) at = ev[(size_t) i].at;
        const int64_t expect = (int64_t) std::llround ((5 * 0.5 + off * 0.001) * SR);
        CHECK (at >= 0 && std::llabs (at - expect) <= 1, "target at %lld expected %lld", (long long) at, (long long) expect);
        n = buildEvents (q, true, SR, ev, ll);
        for (int i = 0; i < n; ++i) if (ev[(size_t) i].tag == 1) CHECK (std::llabs (ev[(size_t) i].at - (int64_t) std::llround (2.5 * SR)) <= 1, "reference on grid");
    }
}

static double goertzel1 (const std::vector<float>& x, double f);
// Band power: average of several bins around f so random noise does not dominate the measurement.
static double goertzel (const std::vector<float>& x, double f)
{
    double s = 0; for (int k = -6; k <= 6; ++k) s += goertzel1 (x, f * std::pow (2.0, k / 24.0));
    return s / 13.0;
}
static double goertzel1 (const std::vector<float>& x, double f)
{
    const double w = 2.0 * 3.14159265358979 * f / SR, c = 2.0 * std::cos (w); double s1 = 0, s2 = 0;
    for (float v : x) { const double s = v + c * s1 - s2; s2 = s1; s1 = s; }
    return (s1 * s1 + s2 * s2 - c * s1 * s2) / ((double) x.size() * x.size());
}

static std::vector<float> run (Engine& e, int n, bool useInput = false, const std::vector<float>* in = nullptr)
{
    std::vector<float> L ((size_t) n, 0.f), R ((size_t) n, 0.f);
    if (in) { L = *in; R = *in; }
    for (int i = 0; i < n; i += 256) e.process (L.data() + i, R.data() + i, std::min (256, n - i), true, useInput, 1.f);
    return L;
}

static void testEq()
{
    for (int band : { 2, 4, 6 })
    {
        Question q; q.valid = true; q.ex = EqFreq; q.answer = band; q.gainDb = 12.f;
        const double f = eqBands()[(size_t) band];
        Engine e; e.prepare (SR);
        e.setLoop (q, 1); run (e, 48000);
        auto flat = run (e, 96000);
        e.setLoop (q, 2); run (e, 24000);
        auto eq = run (e, 96000);
        const double gain = 10.0 * std::log10 (goertzel (eq, f) / goertzel (flat, f));
        const double far = 10.0 * std::log10 (goertzel (eq, f * 4.0) / goertzel (flat, f * 4.0));
        CHECK (gain > 6.0, "boost at %g Hz only %.1f dB", f, gain);
        CHECK (std::fabs (far) < 4.0, "far band changed %.1f dB", far);
    }
    // cut
    Question q; q.valid = true; q.ex = EqFreq; q.answer = 4; q.gainDb = -12.f;
    Engine e; e.prepare (SR); e.setLoop (q, 1); run (e, 48000); auto flat = run (e, 96000); e.setLoop (q, 2); run (e, 24000); auto eq = run (e, 96000);
    CHECK (10.0 * std::log10 (goertzel (eq, 1000.0) / goertzel (flat, 1000.0)) < -6.0, "cut");
    // stop -> input passes dry
    e.setLoop (q, 0);
    std::vector<float> in (48000); for (size_t i = 0; i < in.size(); ++i) in[i] = 0.3f * std::sin (0.05f * (float) i);
    auto out = run (e, 48000, false, &in); double d = 0; for (size_t i = 24000; i < in.size(); ++i) d = std::max (d, (double) std::fabs (out[i] - in[i]));
    CHECK (d < 1e-4, "idle passthrough differs by %g", d);
}

static double rms (const std::vector<float>& x, size_t a, size_t b) { double s = 0; for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i]; return std::sqrt (s / (double) (b - a)); }
static double peak (const std::vector<float>& x, size_t a, size_t b) { double p = 0; for (size_t i = a; i < b; ++i) p = std::max (p, (double) std::fabs (x[i])); return p; }

// Dynamic spread: 95th minus 25th percentile of 20 ms RMS (dB). Compression narrows it.
static double spreadDb (const std::vector<float>& x)
{
    std::vector<double> v; const size_t w = 960;
    for (size_t i = 0; i + w <= x.size(); i += w) v.push_back (20.0 * std::log10 (rms (x, i, i + w) + 1e-9));
    std::sort (v.begin(), v.end());
    return v[(size_t) (0.95 * (double) (v.size() - 1))] - v[(size_t) (0.25 * (double) (v.size() - 1))];
}

static void testCompression()
{
    double prevSpread = 1e9;
    for (int a : { 0, 1, 2, 3, 4 })
    {
        Question q; q.valid = true; q.ex = Compression; q.answer = a;
        Engine e; e.prepare (SR);
        e.setLoop (q, 1); run (e, 48000 * 6);
        auto dry = run (e, 48000 * 8);
        e.setLoop (q, 2); run (e, 48000 * 3);
        auto wet = run (e, 48000 * 8);
        const double crestDry = peak (dry, 0, dry.size()) / rms (dry, 0, dry.size());
        const double crestWet = peak (wet, 0, wet.size()) / rms (wet, 0, wet.size());
        const double lvlDiff = 20.0 * std::log10 (rms (wet, 0, wet.size()) / rms (dry, 0, dry.size()));
        std::printf ("comp amount %d: crest dry %.2f wet %.2f, level diff %.2f dB peaks %.2f/%.2f rms %.3f/%.3f gr %.1f mk %.2f\n", a, crestDry, crestWet, lvlDiff, peak (dry,0,dry.size()), peak (wet,0,wet.size()), rms (dry,0,dry.size()), rms (wet,0,wet.size()), e.getGainReductionDb(), e.getMakeup());
        CHECK (std::fabs (lvlDiff) < 2.0, "level not matched: %.2f dB (amount %d)", lvlDiff, a);
        const double sp = spreadDb (wet), spDry = spreadDb (dry);
        std::printf ("   dynamic spread dry %.1f wet %.1f dB\n", spDry, sp);
        if (a == 0) CHECK (std::fabs (sp - spDry) < 1.5, "amount 0 must be transparent");
        else CHECK (sp < spDry - 0.5, "amount %d should narrow the dynamics", a);
        CHECK (sp <= prevSpread + 0.3, "dynamics should narrow as amount rises (amount %d)", a);
        prevSpread = sp; (void) crestDry; (void) crestWet;
        CHECK (peak (wet, 0, wet.size()) < 1.2, "wet peak %.2f (amount %d)", peak (wet, 0, wet.size()), a);
    }
}

static void testNotesAndIdle()
{
    Question q; q.valid = true; q.ex = Intervals; q.answer = 4; q.rootMidi = 60; q.dir = 0;
    Engine e; e.prepare (SR); e.playNotes (q, false);
    auto out = run (e, 48000 * 4);
    CHECK (peak (out, 0, 24000) > 0.05, "note audible");
    CHECK (peak (out, 48000 * 3, 48000 * 4) < 1e-3, "silent after the notes end");
    CHECK (! e.isPlaying(), "engine returns to idle");
    CHECK (peak (out, 0, out.size()) < 1.0, "no clipping");
    // groove
    Question t; t.valid = true; t.ex = Timing; t.bpm = 120.f; t.answer = 1;
    e.playNotes (t, false); auto g = run (e, 48000 * 6);
    CHECK (peak (g, 0, 5000) > 0.1, "kick at start"); CHECK (peak (g, 0, g.size()) < 1.0, "groove no clipping");
}

int main()
{
    testChoices(); testQuestions(); testProgress(); testIntervalEvents(); testChordEvents(); testTimingEvents();
    testEq(); testCompression(); testNotesAndIdle();
    if (failures) { std::printf ("%d check(s) failed\n", failures); return 1; }
    std::printf ("all engine tests passed\n"); return 0;
}
