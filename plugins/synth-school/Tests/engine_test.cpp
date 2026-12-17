// JUCE-free tests for the Synth School engine, lessons, challenges and matcher.
// Build: g++ -std=c++17 -O2 -ISource Tests/engine_test.cpp
#include "SchoolEngine.h"
#include "Matcher.h"
#include "Lessons.h"
#include "Challenges.h"
#include "FactoryPresets.h"
#include <cstdio>
#include <set>
#include <string>

using namespace ss;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (! (cond)) { ++failures; std::printf ("FAIL %s:%d: ", __FILE__, __LINE__); std::printf (__VA_ARGS__); std::printf ("\n"); } } while (0)

static double rms (const std::vector<float>& x, size_t from = 0, size_t to = 0)
{
    if (to == 0 || to > x.size()) to = x.size();
    double a = 0; for (size_t i = from; i < to; ++i) a += (double) x[i] * x[i];
    return std::sqrt (a / (double) std::max<size_t> (1, to - from));
}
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
static bool allFinite (const std::vector<float>& y) { for (auto x : y) if (! std::isfinite (x)) return false; return true; }

static Params defaults() { float v[NumParams]; defaultValues (v); return paramsFromValues (v); }

static void testParamTable()
{
    const auto& s = paramSpecs();
    CHECK ((int) s.size() == NumParams, "param table has %d entries, enum has %d", (int) s.size(), (int) NumParams);
    std::set<std::string> ids;
    for (auto& sp : s)
    {
        CHECK (ids.insert (sp.id).second, "duplicate id %s", sp.id);
        CHECK (sp.def >= sp.min && sp.def <= sp.max, "%s default out of range", sp.id);
        CHECK (sp.max > sp.min, "%s range", sp.id);
        if (sp.kind == Kind::Choice) CHECK (sp.choices != nullptr, "%s needs choices", sp.id);
    }
    CHECK (findParam ("cutoff") == pCutoff && findParam ("volume") == pVolume && findParam ("nope") < 0, "findParam");
}

static void testPitch()
{
    for (int wave : { 0, 1, 2, 3 })
        for (int note : { 45, 60, 81 })
        {
            Params p = defaults(); p.o1Wave = wave; p.cutoff = 20000;
            auto y = renderNote (p, note, 48000, 0.8f, 1.0f);
            const double want = 440.0 * std::pow (2.0, (note - 69) / 12.0);
            const double got = estimateFreq (y, 48000, 9600);
            CHECK (std::fabs (got / want - 1.0) < 0.01, "wave %d note %d: wanted %.2f got %.2f", wave, note, want, got);
            CHECK (allFinite (y), "finite");
        }
}

static void testOctavesAndDetune()
{
    Params p = defaults(); p.o1Oct = -1;
    const double f = estimateFreq (renderNote (p, 60, 48000, 0.8f, 1.f), 48000, 9600);
    CHECK (std::fabs (f / (261.626 / 2) - 1.0) < 0.01, "o1 oct -1 gives %.2f", f);
    // detuned pair beats: amplitude envelope has a slow ripple (min well below max in a 40 ms window sweep)
    p = defaults(); p.o1Wave = 0; p.o2Wave = 0; p.mix = 1; p.o2Detune = 20;   // 20 ct -> ~3 Hz beat at 261 Hz
    auto y = renderNote (p, 60, 48000, 1.5f, 1.8f);
    double lo = 1e9, hi = 0;
    for (size_t i = 12000; i + 480 < 60000; i += 480) { const double r = rms (y, i, i + 480); lo = std::min (lo, r); hi = std::max (hi, r); }
    CHECK (hi > 4.0 * lo, "detuned sines should beat (lo %.4f hi %.4f)", lo, hi);
}

static void testFilter()
{
    Params open = defaults(); open.cutoff = 20000;
    Params dark = open; dark.cutoff = 300;
    const double ro = rms (renderNote (open, 60, 48000, 0.8f, 1.f), 9600, 40000);
    const double rd = rms (renderNote (dark, 60, 48000, 0.8f, 1.f), 9600, 40000);
    CHECK (rd < ro * 0.5, "low-pass should cut level (%.4f vs %.4f)", rd, ro);
    // High-pass on a low note removes most energy; band-pass on a fundamental at the cutoff keeps it.
    Params hp = open; hp.fType = 1; hp.cutoff = 6000; hp.o1Wave = 0;
    CHECK (rms (renderNote (hp, 48, 48000, 0.8f, 1.f), 9600, 40000) < 0.02 * ro, "high-pass kills a low sine");
    Params bp = open; bp.o1Wave = 0; bp.fType = 2; bp.cutoff = 261.6f; bp.res = 0.3f;
    Params bpFar = bp; bpFar.cutoff = 4000;
    CHECK (rms (renderNote (bp, 60, 48000, 0.8f, 1.f), 9600, 40000) > 5.0 * rms (renderNote (bpFar, 60, 48000, 0.8f, 1.f), 9600, 40000), "band-pass keeps its band");
    // Analytic response: -3 dB-ish at cutoff for res 0 low-pass, flat below, falling above, peak with resonance.
    CHECK (std::fabs (filterMagnitude (0, 1000, 0, 1000) - 0.5f) < 0.01f, "LP magnitude at fc (k=2) is 0.5");
    CHECK (filterMagnitude (0, 1000, 0, 100) > 0.95f && filterMagnitude (0, 1000, 0, 8000) < 0.05f, "LP slope");
    CHECK (filterMagnitude (0, 1000, 0.9f, 1000) > 3.f, "resonant peak");
    // Extreme settings stay finite.
    Params wild = open; wild.res = 1; wild.cutoff = 20; wild.envAmt = 8; wild.lfoDepth = 1; wild.lfoDest = 1; wild.lfoShape = 4; wild.lfoRate = 30; wild.mix = 1; wild.noise = 1;
    CHECK (allFinite (renderNote (wild, 100, 48000, 0.5f, 1.f)), "wild settings finite");
}

static void testEnvelopes()
{
    Params p = defaults(); p.ampA = 400; p.ampR = 400;
    auto y = renderNote (p, 60, 48000, 1.0f, 2.0f);
    CHECK (rms (y, 0, 2400) < 0.4 * rms (y, 24000, 36000), "slow attack ramps in");
    CHECK (rms (y, 90000, 96000) < 0.01 * rms (y, 24000, 36000), "release dies out");
    p = defaults(); p.ampS = 0; p.ampD = 100;
    y = renderNote (p, 60, 48000, 1.0f, 1.5f);
    CHECK (rms (y, 30000, 40000) < 0.02 * rms (y, 0, 4800), "zero sustain decays away while held");
    // filter envelope: positive amount makes the start brighter than the end (zero-crossing density proxy).
    p = defaults(); p.cutoff = 200; p.envAmt = 6; p.fltD = 200; p.fltS = 0;
    y = renderNote (p, 60, 48000, 1.0f, 1.5f);
    CHECK (rms (y, 1000, 4000) > 2.0 * rms (y, 40000, 44000), "filter envelope opens on attack");
}

static void testLfoAndMono()
{
    Params p = defaults(); p.lfoDest = 2; p.lfoDepth = 1; p.lfoRate = 4; p.lfoShape = 3;
    auto y = renderNote (p, 60, 48000, 1.2f, 1.5f);
    double lo = 1e9, hi = 0;
    for (size_t i = 4800; i + 2400 < 48000; i += 2400) { const double r = rms (y, i, i + 2400); lo = std::min (lo, r); hi = std::max (hi, r); }
    CHECK (hi > 1.6 * lo, "amp LFO modulates level (lo %.4f hi %.4f)", lo, hi);

    // Mono: two keys give one note (the last), and releasing it falls back to the held one.
    Synth s; s.prepare (48000);
    p = defaults(); p.mono = true; p.o1Wave = 0; p.cutoff = 20000; s.setParams (p);
    s.noteOn (48, 0.8f); s.noteOn (60, 0.8f);
    std::vector<float> a (24000);
    for (size_t i = 0; i < a.size(); i += 64) s.process (a.data() + i, nullptr, 64);
    CHECK (std::fabs (estimateFreq (a, 48000, 12000) / 261.63 - 1.0) < 0.02, "mono plays the last note");
    s.noteOff (60);
    for (size_t i = 0; i < a.size(); i += 64) s.process (a.data() + i, nullptr, 64);
    CHECK (std::fabs (estimateFreq (a, 48000, 12000) / 130.81 - 1.0) < 0.02, "mono falls back to held note");
    // Glide: with glide the pitch from 48 to 60 is between the two shortly after the new note.
    p.glideMs = 400; s.setParams (p);
    s.noteOn (72, 0.8f);
    std::vector<float> g (4800);
    for (size_t i = 0; i < g.size(); i += 64) s.process (g.data() + i, nullptr, 64);
    const double fg = estimateFreq (g, 48000, 2400);
    CHECK (fg > 150 && fg < 520, "glide in flight (%.1f Hz)", fg);
}

static void testPoly()
{
    Synth s; s.prepare (48000); s.setParams (defaults());
    for (int n = 48; n < 60; ++n) s.noteOn (n, 0.8f);   // more notes than voices: steals, never blows up
    std::vector<float> a (4800);
    for (size_t i = 0; i < a.size(); i += 64) s.process (a.data() + i, nullptr, 64);
    CHECK (allFinite (a) && rms (a) > 0.001, "poly output");
    CHECK (s.voicesActive.load() <= kVoices, "voice cap");
    s.allNotesOff();
    for (int k = 0; k < 400; ++k) s.process (a.data(), nullptr, 64);
    CHECK (s.voicesActive.load() == 0, "voices free after release (%d)", s.voicesActive.load());
}

static void testDeterminism()
{
    Params p = defaults(); p.noise = 0.5f; p.lfoShape = 4; p.lfoDest = 1; p.lfoDepth = 0.5f;
    CHECK (renderNote (p, 60, 24000, 0.5f, 0.8f) == renderNote (p, 60, 24000, 0.5f, 0.8f), "renders are deterministic");
}

static void testLessons()
{
    const auto& L = getLessons();
    CHECK (L.size() >= 8, "lesson count");
    for (size_t li = 0; li < L.size(); ++li)
    {
        float v[NumParams]; defaultValues (v); applyOverrides (v, L[li].start);
        for (size_t si = 0; si < L[li].steps.size(); ++si)
        {
            const auto& st = L[li].steps[si];
            CHECK (! stepMet (st, v), "lesson %zu step %zu is already met at the lesson start", li + 1, si + 1);
            CHECK (st.task && st.why && ! st.conds.empty(), "lesson %zu step %zu text", li + 1, si + 1);
        }
        // Solve each step in order, the way a student would, and check that the course can be completed.
        for (size_t si = 0; si < L[li].steps.size(); ++si)
        {
            const auto& st = L[li].steps[si];
            for (auto& c : st.conds)
            {
                const int k = findParam (c.id);
                CHECK (k >= 0, "lesson %zu step %zu unknown param %s", li + 1, si + 1, c.id);
                if (k < 0) continue;
                const auto& sp = paramSpecs()[(size_t) k];
                const float cand[3] = { std::min (std::max (c.lo, sp.min), sp.max), std::min (std::max (c.hi, sp.min), sp.max),
                                        std::min (std::max ((c.lo + c.hi) * 0.5f, sp.min), sp.max) };
                bool ok = false;
                for (float cv : cand) { float t[NumParams]; for (int q = 0; q < NumParams; ++q) t[q] = v[q]; t[k] = cv; if (condMet (c, t)) { v[k] = cv; ok = true; break; } }
                CHECK (ok, "lesson %zu step %zu: cannot satisfy %s in [%g, %g] within the param range", li + 1, si + 1, c.id, c.lo, c.hi);
            }
            CHECK (stepMet (st, v), "lesson %zu step %zu not met after solving", li + 1, si + 1);
        }
    }
}

static void testChallenges()
{
    const auto& C = getChallenges();
    CHECK (C.size() >= 10, "challenge count");
    for (auto& c : C)
    {
        const Params t = paramsFromOverrides (c.target);
        const auto self = scoreMatch (t, t, c.note);
        CHECK (self.total > 99.f, "%s: a perfect copy scores %.1f", c.name, self.total);
        const auto blank = scoreMatch (defaults(), t, c.note);
        CHECK (blank.total < 80.f, "%s: the default patch should not pass (scored %.1f)", c.name, blank.total);
        // A small slip stays on the passing side.
        Params near = t; near.cutoff = std::min (20000.f, near.cutoff * 1.12f); near.ampR *= 1.1f;
        const auto n = scoreMatch (near, t, c.note);
        CHECK (n.total > 80.f, "%s: a close patch should pass (scored %.1f)", c.name, n.total);
        CHECK (n.total <= self.total + 1e-3f, "closer is not better?");
        std::printf ("  %-18s copy %.1f  near %.1f  default %.1f  (tone %.2f env %.2f motion %.2f)\n", c.name, self.total, n.total, blank.total, blank.tone, blank.envelope, blank.motion);
    }
    // Hints point the right way: a much brighter patch is told to darken.
    Params dull = defaults(); dull.cutoff = 500;
    Params bright = defaults(); bright.cutoff = 12000;
    const auto r = scoreMatch (bright, dull, 60);
    CHECK (r.brighterBy > 0.5f, "brighter patch reports positive (%.2f)", r.brighterBy);
    CHECK (std::string (r.hint).find ("too bright") != std::string::npos, "hint: %s", r.hint);
    const auto r2 = scoreMatch (dull, bright, 60);
    CHECK (r2.brighterBy < -0.5f, "duller patch reports negative (%.2f)", r2.brighterBy);
}

static void testPresets()
{
    const auto& P = getFactoryPresets();
    CHECK (P.size() >= 20, "preset count %zu", P.size());
    std::set<std::string> names;
    for (auto& pr : P)
    {
        CHECK (names.insert (pr.name).second, "duplicate preset %s", pr.name);
        CHECK (pr.explain && std::strlen (pr.explain) > 30 && ! pr.notes.empty(), "%s needs an explainer", pr.name);
        for (auto& kv : pr.values)
        {
            const int k = findParam (kv.first);
            CHECK (k >= 0, "%s: unknown param %s", pr.name, kv.first);
            if (k >= 0) CHECK (kv.second >= paramSpecs()[(size_t) k].min && kv.second <= paramSpecs()[(size_t) k].max, "%s: %s out of range", pr.name, kv.first);
        }
        for (auto& n : pr.notes) CHECK (findParam (n.id) >= 0, "%s: note for unknown param %s", pr.name, n.id);
        const Params p = paramsFromOverrides (pr.values);
        auto y = renderNote (p, 60, 24000, 0.6f, 0.9f);
        CHECK (allFinite (y) && rms (y) > 0.003, "%s makes sound (rms %.4f)", pr.name, rms (y));
        CHECK (rms (y) < 0.9, "%s is not clipping hard", pr.name);
    }
}

int main()
{
    testParamTable(); testPitch(); testOctavesAndDetune(); testFilter(); testEnvelopes(); testLfoAndMono(); testPoly();
    testDeterminism(); testLessons(); testChallenges(); testPresets();
    std::printf ("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
