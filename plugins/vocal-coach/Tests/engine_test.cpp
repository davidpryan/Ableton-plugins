// Vocal Coach - engine tests (no JUCE). Run: engine_test
#include "Engine/CoachCore.h"
#include <cstdio>
#include <functional>
#include <limits>
#include <string>

using namespace vc;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (!(cond)) { ++failures; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static constexpr double kPi = 3.14159265358979323846;
static constexpr double SR = 44100.0;

// A voice-like source: harmonics with falling amplitude, 8 ms fades, a little breath noise.
struct Voice {
    double phase = 0; uint32_t seed = 1;
    float tick(double midi, double amp, double fade)    // fade 0..1 envelope supplied by caller
    {
        const double f = 440.0 * std::pow(2.0, (midi - 69.0) / 12.0);
        phase += 2 * kPi * f / SR;
        double s = 0;
        for (int k = 1; k <= 6; ++k) s += std::sin(k * phase) / (k * 1.3);
        seed = seed * 1664525u + 1013904223u;
        const double noise = ((seed >> 8) & 0xffff) / 32768.0 - 1.0;
        return (float) (amp * fade * (0.6 * s + 0.01 * noise));
    }
};

static std::vector<float> tone(double midi, double seconds, double amp = 0.3)
{
    Voice v; std::vector<float> o;
    const int n = (int) (seconds * SR);
    for (int i = 0; i < n; ++i) {
        const double t = i / SR;
        o.push_back(v.tick(midi, amp, std::min(1.0, std::min(t, seconds - t) / 0.008)));
    }
    return o;
}

static CoachParams baseParams(int ex, int root = 55)
{
    CoachParams p; p.exercise = ex; p.root = root; p.bpm = 120.f; p.mode = Mode::Exercise; p.guideOn = true;
    return p;
}

static void runCore(CoachCore& core, const std::vector<float>& in, std::vector<float>* guideOut = nullptr)
{
    std::vector<float> g(256);
    for (size_t i = 0; i < in.size(); i += 256) {
        const int n = (int) std::min<size_t>(256, in.size() - i);
        core.process(in.data() + i, g.data(), n);
        if (guideOut) guideOut->insert(guideOut->end(), g.begin(), g.begin() + n);
    }
}

// Sings the exercise exactly as scheduled (after the 4-beat count-in), with an optional pitch offset in semitones.
static std::vector<float> singExercise(const Exercise& ex, int root, double bpm, double offsetSemis, int octaveShift = 0, double extraSeconds = 1.0)
{
    const double spb = 60.0 / bpm;
    std::vector<float> out;
    Voice v;
    out.insert(out.end(), (size_t) (4 * spb * SR), 0.f);
    for (auto& s : ex.steps) {
        const int n = (int) (s.beats * spb * SR);
        for (int i = 0; i < n; ++i) {
            if (s.rest) { out.push_back(0.f); continue; }
            const double t = i / SR, dur = n / SR;
            out.push_back(v.tick(root + s.semi + offsetSemis + 12 * octaveShift, 0.3, std::min(1.0, std::min(t, dur - t) / 0.008)));
        }
    }
    out.insert(out.end(), (size_t) (extraSeconds * SR), 0.f);
    return out;
}

static void testPitchTracker()
{
    PitchTracker pt; pt.prepare(SR); pt.setRange(PitchTracker::Mid);
    for (float m : { 48.f, 57.f, 69.f, 76.f }) {
        pt.reset();
        std::vector<PitchTracker::Frame> fr;
        auto x = tone(m, 0.6);
        pt.process(x.data(), (int) x.size(), fr);
        int voiced = 0; double err = 0;
        for (size_t i = fr.size() / 2; i < fr.size(); ++i) if (fr[i].voiced) { ++voiced; err += std::abs(fr[i].midi - m); }
        CHECK(voiced > 20, "tracker voiced frames for midi %.0f = %d", m, voiced);
        CHECK(voiced > 0 && err / voiced < 0.1, "tracker error for midi %.0f = %.3f", m, voiced ? err / voiced : -1.0);
    }
}

static void testSequencer()
{
    const Exercise& ex = exercises()[0];      // lip trill: 9 beats
    Sequencer s; s.prepare(SR);
    s.start(&ex, 120.0, false, 4);
    int clicks = 0, samples = 0;
    int firstTarget = -1; float firstTargetT = 0;
    while (s.phase() != Sequencer::Done && samples < (int) (30 * SR)) {
        if (s.tick()) ++clicks;
        ++samples;
        if (firstTarget < 0 && s.targetActive()) { firstTarget = samples; firstTargetT = samples / (float) SR; }
    }
    CHECK(clicks == 4, "count-in clicks = %d", clicks);
    CHECK(std::abs(firstTargetT - 2.0f) < 0.01f, "first target at %.3f s (want 2.0)", firstTargetT);
    CHECK(std::abs(samples / SR - (2.0 + 4.5)) < 0.02, "total %.3f s (want 6.5)", samples / SR);
    CHECK(s.consumeFinished() && !s.consumeFinished(), "finished flag is one-shot");
    // step boundaries
    s.start(&ex, 120.0, false, 0);
    for (int i = 0; i < (int) (0.75 * SR); ++i) s.tick();
    CHECK(s.step() == 1 && s.targetSemi() == 2, "step at 0.75 s = %d semi %d", s.step(), s.targetSemi());
    CHECK(s.stepAgeSec() > 0.24f && s.stepAgeSec() < 0.26f, "step age %.3f", s.stepAgeSec());
    // looping
    s.start(&ex, 120.0, true, 0);
    for (int i = 0; i < (int) (5.0 * SR); ++i) s.tick();
    CHECK(s.phase() == Sequencer::Running && s.loops() >= 1 && s.step() >= 0, "loop wraps (loops %d)", s.loops());
}

static void testExercises()
{
    CHECK(numExercises() >= 14, "exercise count %d", numExercises());
    int warm = 0, songs = 0;
    for (auto& e : exercises()) {
        CHECK(!e.steps.empty() && e.totalBeats > 0.f, "%s has steps", e.name);
        for (auto& s : e.steps) CHECK(s.beats > 0.f, "%s step beats", e.name);
        CHECK(e.maxSemi >= e.minSemi && e.maxSemi - e.minSemi <= 24, "%s span %d", e.name, e.maxSemi - e.minSemi);
        (e.category == 0 ? warm : songs)++;
    }
    CHECK(warm >= 8 && songs >= 5, "warm-ups %d songs %d", warm, songs);
}

static void testScoring()
{
    const int ex = 0;
    const auto& e = exercises()[(size_t) ex];
    // perfect singing
    {
        CoachCore c; c.prepare(SR); auto p = baseParams(ex); c.setParams(p); c.requestStart();
        runCore(c, singExercise(e, p.root, p.bpm, 0.0));
        auto r = c.lastRun();
        CHECK(c.finishedRuns.load() == 1, "run finished (%d)", c.finishedRuns.load());
        CHECK(r.accuracy > 0.85f, "perfect accuracy %.2f", r.accuracy);
        CHECK(std::abs(r.biasCents) < 15.f, "perfect bias %.1f", r.biasCents);
        CHECK(starsFor(r.accuracy, r.frames) >= 2, "perfect stars");
    }
    // 50 cents flat: low accuracy at 35 cent tolerance, bias about -50, tip says flat
    {
        CoachCore c; c.prepare(SR); auto p = baseParams(ex); c.setParams(p); c.requestStart();
        runCore(c, singExercise(e, p.root, p.bpm, -0.5));
        auto r = c.lastRun();
        CHECK(r.accuracy < 0.3f, "flat accuracy %.2f", r.accuracy);
        CHECK(r.biasCents < -35.f && r.biasCents > -65.f, "flat bias %.1f", r.biasCents);
        CHECK(coachTip(r).find("flat") != std::string::npos, "flat tip: %s", coachTip(r).c_str());
    }
    // sharp by 25 cents is inside the 35 cent tolerance but still reported as sharp bias
    {
        CoachCore c; c.prepare(SR); auto p = baseParams(ex); c.setParams(p); c.requestStart();
        runCore(c, singExercise(e, p.root, p.bpm, 0.25));
        auto r = c.lastRun();
        CHECK(r.accuracy > 0.8f, "slightly sharp accuracy %.2f", r.accuracy);
        CHECK(r.biasCents > 15.f, "sharp bias %.1f", r.biasCents);
        CHECK(coachTip(r).find("sharp") != std::string::npos, "sharp tip: %s", coachTip(r).c_str());
    }
    // an octave down counts when octave-tolerant, not when it is off
    {
        CoachCore c; c.prepare(SR); auto p = baseParams(ex, 60); c.setParams(p); c.requestStart();
        runCore(c, singExercise(e, p.root, p.bpm, 0.0, -1));
        CHECK(c.lastRun().accuracy > 0.85f, "octave-tolerant accuracy %.2f", c.lastRun().accuracy);
        CoachCore d; d.prepare(SR); p.octaveTolerant = false; d.setParams(p); d.requestStart();
        runCore(d, singExercise(e, p.root, p.bpm, 0.0, -1));
        CHECK(d.lastRun().accuracy < 0.1f, "strict octave accuracy %.2f", d.lastRun().accuracy);
    }
    // silence: nothing is detected
    {
        CoachCore c; c.prepare(SR); auto p = baseParams(ex); c.setParams(p); c.requestStart();
        std::vector<float> silence((size_t) (9.0 * SR), 0.f);
        runCore(c, silence);
        auto r = c.lastRun();
        CHECK(r.accuracy == 0.f && r.voicedFrac == 0.f, "silence accuracy %.2f voiced %.2f", r.accuracy, r.voicedFrac);
        CHECK(coachTip(r).find("not picked up") != std::string::npos || coachTip(r).find("louder") != std::string::npos, "silence tip: %s", coachTip(r).c_str());
    }
}

static void testGuideAndLive()
{
    CoachCore c; c.prepare(SR); auto p = baseParams(7, 55); c.setParams(p); c.requestStart();   // long tones
    std::vector<float> guide;
    runCore(c, std::vector<float>((size_t) (3.0 * SR), 0.f), &guide);    // 2 s count-in + 1 s of the first note
    float pk = 0; bool finite = true;
    for (size_t i = 0; i < guide.size(); ++i) { pk = std::max(pk, std::abs(guide[i])); finite = finite && std::isfinite(guide[i]); }
    CHECK(finite && pk > 0.02f && pk < 1.0f, "guide peak %.3f", pk);
    CHECK(std::abs(c.targetMidi.load() - 55.f) < 0.01f, "live target %.2f", c.targetMidi.load());
    CHECK(c.phase.load() == Sequencer::Running && c.step.load() == 0, "live phase/step %d/%d", c.phase.load(), c.step.load());
    // guide tone is silent (but the count-in click still plays) when off
    CoachCore d; d.prepare(SR); p.guideOn = false; d.setParams(p); d.requestStart();
    std::vector<float> g2; runCore(d, std::vector<float>((size_t) (3.0 * SR), 0.f), &g2);
    float late = 0; for (size_t i = (size_t) (2.5 * SR); i < g2.size(); ++i) late = std::max(late, std::abs(g2[i]));
    CHECK(late < 1e-4f, "guide off is silent after count-in (%.5f)", late);
    // stop
    d.requestStop(); runCore(d, std::vector<float>(512, 0.f));
    CHECK(d.phase.load() == Sequencer::Idle, "stop returns to idle");
}

static void testFollowAndFree()
{
    // Follow MIDI: held note is the target, sung on pitch scores well
    CoachCore c; c.prepare(SR);
    CoachParams p; p.mode = Mode::Follow; c.setParams(p); c.requestStart();
    c.noteOn(62);
    runCore(c, tone(62.0, 1.5));
    CHECK(std::abs(c.targetMidi.load() - 62.f) < 0.01f, "follow target %.2f", c.targetMidi.load());
    CHECK(c.scoredFrames.load() > 100 && c.accuracy.load() > 0.85f, "follow accuracy %.2f over %d frames", c.accuracy.load(), c.scoredFrames.load());
    c.noteOff(62);
    runCore(c, std::vector<float>(1024, 0.f));
    CHECK(c.targetMidi.load() < 0.f, "follow target cleared on note off");
    // Free: reports cents from the nearest note and scores nothing
    CoachCore f; f.prepare(SR);
    CoachParams q; q.mode = Mode::Free; f.setParams(q);
    runCore(f, tone(60.3, 1.0));
    CHECK(std::abs(f.cents.load() - 30.f) < 8.f, "free cents %.1f", f.cents.load());
    CHECK(f.scoredFrames.load() == 0, "free mode does not score");
}

static void testRange()
{
    RangeFinder r; r.reset();
    CHECK(!r.info().valid, "empty range invalid");
    // steady notes C3..G4 (48..67), 0.6 s each
    for (int n = 48; n <= 67; ++n) for (int i = 0; i < 110; ++i) r.feed(true, (float) n, 0.0055f);
    auto i = r.info();
    CHECK(i.valid && i.low == 48 && i.high == 67, "range %d..%d", i.low, i.high);
    CHECK(i.comfLow >= 48 && i.comfLow <= 52 && i.comfHigh >= 63 && i.comfHigh <= 67, "comfortable %d..%d", i.comfLow, i.comfHigh);
    CHECK(i.voice == 2 || i.voice == 1, "voice %s", RangeFinder::voiceName(i.voice));
    // a glide through 80..90 does not extend the range
    for (int k = 0; k < 270; ++k) r.feed(true, 80.f + k * (10.f / 270.f), 0.0055f);   // 10 semitones in 1.5 s
    CHECK(r.info().high == 67, "glide ignored (high %d)", r.info().high);
    // a very brief squeak does not count
    for (int k = 0; k < 20; ++k) r.feed(true, 84.f, 0.0055f);
    CHECK(r.info().high == 67, "squeak ignored");
    // classification
    CHECK(RangeFinder::classify(40, 64) == 0, "bass");
    CHECK(RangeFinder::classify(60, 84) == 5, "soprano");
    CHECK(RangeFinder::classify(53, 77) == 3, "alto");
    CHECK(RangeFinder::classify(60, 64) == -1, "too narrow to classify");
    // fit
    const auto& e = exercises()[0];
    const int root = RangeFinder::fitRoot(i, e);
    CHECK(root + e.minSemi >= i.comfLow && root + e.maxSemi <= i.comfHigh, "fit %d (+%d..+%d) inside %d..%d", root, e.minSemi, e.maxSemi, i.comfLow, i.comfHigh);
    // persistence
    RangeFinder r2; r2.fromString(r.toString());
    auto j = r2.info();
    CHECK(j.low == i.low && j.high == i.high, "round trip %d..%d", j.low, j.high);
    r2.fromString("garbage,5:nan,60:-3,70:0.1,zz");
    CHECK(r2.info().valid == false, "garbage and sub-threshold entries ignored");
    // core publishes range while singing
    CoachCore c; c.prepare(SR); CoachParams p; p.mode = Mode::Free; c.setParams(p);
    for (int n : { 52, 55, 60 }) runCore(c, tone((double) n, 0.8));
    CHECK(c.rangeLow.load() == 52 && c.rangeHigh.load() == 60, "core range %d..%d", c.rangeLow.load(), c.rangeHigh.load());
    c.requestResetRange(); runCore(c, std::vector<float>(256, 0.f));
    CHECK(c.rangeLow.load() == 0, "range reset");
    c.loadRange(r.toString()); runCore(c, std::vector<float>(256, 0.f));
    CHECK(c.rangeLow.load() == 48 && c.rangeHigh.load() == 67, "restored range %d..%d", c.rangeLow.load(), c.rangeHigh.load());
    CHECK(!c.rangeText().empty(), "range text published for saving");
}

// ---- technique
static uint32_t runTech(const std::vector<float>& x, bool voiced, float f0, TechniqueMonitor& t)
{
    for (size_t i = 0; i < x.size(); i += 441) {
        const int n = (int) std::min<size_t>(441, x.size() - i);
        t.process(x.data() + i, n, voiced, f0);
    }
    return t.activeMask();
}
static bool has(uint32_t m, int a) { return (m >> a) & 1u; }

static void testTechnique()
{
    // healthy singing at about -20 dBFS RMS over a quiet room: no alerts
    {
        TechniqueMonitor t; t.prepare(SR);
        uint32_t m = 0;
        for (int phrase = 0; phrase < 4; ++phrase) {
            auto x = tone(60.0, 1.5, 0.2);
            m = runTech(x, true, 262.f, t);
            std::vector<float> gap((size_t) (1.0 * SR), 0.f); uint32_t seed = 5u + (uint32_t) phrase;
            for (auto& s : gap) { seed = seed * 1664525u + 1013904223u; s = 0.0005f * (((seed >> 8) & 0xffff) / 32768.f - 1.f); }
            m |= runTech(gap, false, 0.f, t);
            CHECK(m == 0, "healthy voice mask 0x%x in phrase %d", m, phrase);
        }
    }
    // clipping
    {
        TechniqueMonitor t; t.prepare(SR);
        auto x = tone(60.0, 1.0, 1.6);
        for (auto& s : x) s = std::clamp(s, -1.f, 1.f);
        CHECK(has(runTech(x, true, 262.f, t), TechniqueMonitor::Clip), "clip detected");
        // and it decays after the hold time
        std::vector<float> quiet = tone(60.0, 4.0, 0.2);
        CHECK(!has(runTech(quiet, true, 262.f, t), TechniqueMonitor::Clip), "clip alert releases");
    }
    // too quiet
    {
        TechniqueMonitor t; t.prepare(SR);
        auto x = tone(60.0, 3.0, 0.004);
        CHECK(has(runTech(x, true, 262.f, t), TechniqueMonitor::TooQuiet), "too quiet detected");
        auto y = tone(60.0, 4.0, 0.2);
        CHECK(!has(runTech(y, true, 262.f, t), TechniqueMonitor::TooQuiet), "too quiet clears when louder");
    }
    // plosive: a short, strong low-frequency thump
    {
        TechniqueMonitor t; t.prepare(SR);
        std::vector<float> x((size_t) (1.0 * SR), 0.f);
        for (int i = 0; i < (int) (0.08 * SR); ++i) x[(size_t) (0.3 * SR) + (size_t) i] = 0.6f * (float) std::sin(2 * kPi * 50.0 * i / SR) * (float) std::exp(-i / (0.03 * SR));
        CHECK(has(runTech(x, false, 0.f, t), TechniqueMonitor::Plosive), "plosive detected");
        // a normal sung low note does not trigger it
        TechniqueMonitor u; u.prepare(SR);
        auto low = tone(43.0, 1.0, 0.3);
        CHECK(!has(runTech(low, true, 98.f, u), TechniqueMonitor::Plosive), "low sung note is not a plosive");
    }
    // harsh S: strong high-frequency noise
    {
        TechniqueMonitor t; t.prepare(SR);
        std::vector<float> x((size_t) (0.6 * SR)); uint32_t seed = 7; float prev = 0;
        for (auto& s : x) { seed = seed * 1664525u + 1013904223u; const float n = ((seed >> 8) & 0xffff) / 32768.f - 1.f; s = 0.3f * (n - prev); prev = n; }
        CHECK(has(runTech(x, false, 0.f, t), TechniqueMonitor::Sibilance), "sibilance detected");
        TechniqueMonitor u; u.prepare(SR);
        CHECK(!has(runTech(tone(60.0, 1.0, 0.3), true, 262.f, u), TechniqueMonitor::Sibilance), "voice is not sibilance");
    }
    // proximity boom: a high note with a loud 80 Hz rumble under it
    {
        TechniqueMonitor t; t.prepare(SR);
        auto x = tone(72.0, 2.0, 0.05);
        for (size_t i = 0; i < x.size(); ++i) x[i] += 0.25f * (float) std::sin(2 * kPi * 80.0 * i / SR);
        CHECK(has(runTech(x, true, 523.f, t), TechniqueMonitor::Boomy), "boom detected");
    }
    // noisy room: voice sits only a few dB above a loud floor
    {
        TechniqueMonitor t; t.prepare(SR);
        uint32_t seed = 3; uint32_t m = 0;
        for (int phrase = 0; phrase < 4; ++phrase) {
            auto x = tone(60.0, 1.5, 0.05);
            std::vector<float> gap((size_t) (1.0 * SR), 0.f);
            for (auto& s : x) { seed = seed * 1664525u + 1013904223u; s += 0.03f * (((seed >> 8) & 0xffff) / 32768.f - 1.f); }
            for (auto& s : gap) { seed = seed * 1664525u + 1013904223u; s = 0.03f * (((seed >> 8) & 0xffff) / 32768.f - 1.f); }
            runTech(x, true, 262.f, t); m = runTech(gap, false, 0.f, t);
        }
        CHECK(has(m, TechniqueMonitor::NoisyRoom), "noisy room detected (floor %.1f dB)", t.noiseFloorDb());
    }
    // every alert has text
    for (int a = 0; a < TechniqueMonitor::NumAlerts; ++a)
        CHECK(std::string(TechniqueMonitor::name(a)).size() > 3 && std::string(TechniqueMonitor::advice(a)).size() > 20, "alert text %d", a);
}

static void testRobustness()
{
    CoachCore c; c.prepare(48000.0); CoachParams p; c.setParams(p); c.requestStart();
    std::vector<float> junk(100000), out(100000);
    uint32_t seed = 9;
    for (auto& s : junk) { seed = seed * 1664525u + 1013904223u; s = ((seed >> 8) & 0xffff) / 32768.f - 1.f; }
    junk[500] = std::numeric_limits<float>::quiet_NaN(); junk[900] = std::numeric_limits<float>::infinity();
    c.process(junk.data(), out.data(), (int) junk.size());
    bool ok = true; for (float s : out) ok = ok && std::isfinite(s);
    CHECK(ok, "guide output finite with NaN/Inf/noise input");
    CHECK(std::isfinite(c.cents.load()) && std::isfinite(c.accuracy.load()), "live values finite");
    for (double sr : { 22050.0, 44100.0, 96000.0, 192000.0 }) {
        CoachCore d; d.prepare(sr); d.setParams(p); d.requestStart();
        std::vector<float> in((size_t) sr, 0.1f), o((size_t) sr);
        d.process(in.data(), o.data(), (int) in.size());
        bool fin = true; for (float s : o) fin = fin && std::isfinite(s);
        CHECK(fin, "finite at %.0f Hz", sr);
    }
}

int main()
{
    testPitchTracker();
    testSequencer();
    testExercises();
    testScoring();
    testGuideAndLive();
    testFollowAndFree();
    testRange();
    testTechnique();
    testRobustness();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
