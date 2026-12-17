// JUCE-free tests for the Sub Swell engine. Exit code 0 = all passed.
#include "Engine/SubEngine.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <vector>

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { ++failures; std::printf("FAIL %s:%d  %s  ", __FILE__, __LINE__, #cond); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

constexpr double SR = 48000.0;

static std::vector<float> render(ss::SubEngine& e, int n, int block = 256) {
    std::vector<float> out((size_t) n);
    for (int i = 0; i < n; i += block) e.process(out.data() + i, std::min(block, n - i));
    return out;
}
static float rms(const std::vector<float>& v, int a, int b) {
    double s = 0; for (int i = a; i < b; ++i) s += (double) v[(size_t) i] * v[(size_t) i];
    return (float) std::sqrt(s / std::max(1, b - a));
}
// frequency from upward zero crossings between a and b
static double freqOf(const std::vector<float>& v, int a, int b) {
    int first = -1, last = -1, cnt = 0;
    for (int i = a + 1; i < b; ++i)
        if (v[(size_t) i - 1] < 0.f && v[(size_t) i] >= 0.f) { if (first < 0) first = i; last = i; ++cnt; }
    if (cnt < 2) return 0.0;
    return (cnt - 1) * SR / (double) (last - first);
}
static ss::Params steady() {
    ss::Params p;
    p.pitchAmt = 0.f; p.attackMs = 1.f; p.decayMs = 500.f; p.sustain = 1.f; p.releaseMs = 100.f;
    p.drive = 0.f; p.toneHz = 18000.f; p.hpHz = 5.f; p.levelDb = 0.f; p.velLevel = 0.f; p.velPunch = 0.f;
    p.glideMode = ss::GlideOff; p.duckTrig = ss::DuckOff;
    return p;
}
static float midiToHz(int n) { return 440.f * std::pow(2.f, (n - 69) / 12.f); }

static void testPitch() {
    ss::SubEngine e; ss::Params p = steady(); e.prepare(SR); e.setParams(p);
    e.noteOn(33, 1.f);
    auto o = render(e, 48000);
    const double f = freqOf(o, 4800, 48000);
    CHECK(std::fabs(f - midiToHz(33)) < 0.6, "got %.2f Hz want %.2f", f, midiToHz(33));
    p.transpose = 12.f; e.setParams(p);
    auto o2 = render(e, 24000);
    CHECK(std::fabs(freqOf(o2, 9600, 24000) - 2 * midiToHz(33)) < 2.0, "transpose +12");
    p.transpose = 0.f; p.fine = 100.f; e.setParams(p);
    auto o3 = render(e, 24000);
    CHECK(std::fabs(freqOf(o3, 9600, 24000) - midiToHz(34)) < 1.0, "fine +100 cents");
}
static void testWaves() {
    for (int w = 0; w < ss::kNumWaves; ++w) {
        ss::SubEngine e; ss::Params p = steady(); p.wave = w; e.prepare(SR); e.setParams(p);
        e.noteOn(36, 1.f);
        auto o = render(e, 48000);
        float mx = 0; for (float v : o) mx = std::max(mx, std::fabs(v));
        CHECK(mx > 0.5f && mx <= 1.0f, "wave %d peak %.3f", w, mx);
        CHECK(std::fabs(freqOf(o, 4800, 48000) - midiToHz(36)) < 1.0, "wave %d freq", w);
    }
}
static void testPitchEnvelope() {
    ss::SubEngine e; ss::Params p = steady(); p.pitchAmt = 24.f; p.pitchTimeMs = 100.f; p.pitchCurve = 0.f; e.prepare(SR); e.setParams(p);
    e.noteOn(33, 1.f);
    auto o = render(e, 48000);
    const double early = freqOf(o, 100, 1500), late = freqOf(o, 24000, 48000);
    CHECK(early > 1.8 * late, "early %.1f late %.1f", early, late);
    CHECK(std::fabs(late - midiToHz(33)) < 0.8, "settles to note: %.2f", late);
}
static void testAmpEnvelope() {
    ss::SubEngine e; ss::Params p = steady(); p.sustain = 0.5f; p.decayMs = 200.f; p.releaseMs = 150.f; e.prepare(SR); e.setParams(p);
    e.noteOn(40, 1.f);
    auto o = render(e, 48000);
    const float s = rms(o, 30000, 48000);
    CHECK(s > 0.5f * 0.707f * 0.9f && s < 0.5f * 0.707f * 1.1f, "sustain level rms %.3f", s);
    e.noteOff(40);
    auto r = render(e, 48000);
    CHECK(rms(r, 40000, 48000) < 1e-3f, "silent after release");
    CHECK(!e.isActive(), "engine idle");
    // 808 style: sustain 0 decays by itself
    p.sustain = 0.f; p.decayMs = 300.f; e.setParams(p); e.noteOn(40, 1.f);
    auto d = render(e, 48000);
    CHECK(rms(d, 0, 2400) > 0.3f && rms(d, 40000, 48000) < 0.01f, "decay-to-zero");
}
static void testGlide() {
    ss::SubEngine e; ss::Params p = steady(); p.glideMode = ss::GlideLegato; p.glideMs = 200.f; e.prepare(SR); e.setParams(p);
    e.noteOn(33, 1.f); render(e, 24000);
    e.noteOn(45, 1.f);   // overlapping: slide up one octave
    auto o = render(e, 96000);
    const double a = freqOf(o, 0, 2400), z = freqOf(o, 80000, 96000);
    CHECK(a < 90.0 && a >= midiToHz(33) - 1, "starts near old pitch %.1f", a);
    CHECK(std::fabs(z - midiToHz(45)) < 1.5, "reaches new pitch %.2f vs %.2f", z, midiToHz(45));
    // non-overlapping notes do not glide in legato mode
    e.noteOff(45); e.noteOff(33); render(e, 24000);
    e.noteOn(36, 1.f);
    auto q = render(e, 12000);
    CHECK(std::fabs(freqOf(q, 2400, 12000) - midiToHz(36)) < 1.0, "no glide when detached");
    // always mode
    p.glideMode = ss::GlideAlways; e.setParams(p); e.allNotesOff(); render(e, 24000);
    e.noteOn(48, 1.f);
    auto g = render(e, 4800);
    CHECK(freqOf(g, 0, 2400) < midiToHz(48) - 5, "always glides from previous pitch");
}
static void testHeldNoteReturn() {
    ss::SubEngine e; ss::Params p = steady(); e.prepare(SR); e.setParams(p);
    e.noteOn(33, 1.f); e.noteOn(40, 1.f); render(e, 4800);
    e.noteOff(40);
    auto o = render(e, 24000);
    CHECK(std::fabs(freqOf(o, 4800, 24000) - midiToHz(33)) < 1.0, "returns to held note");
    e.sustainPedal(true); e.noteOff(33);
    auto s = render(e, 4800);
    CHECK(rms(s, 2400, 4800) > 0.3f, "pedal holds");
    e.sustainPedal(false);
    auto r = render(e, 48000);
    CHECK(rms(r, 40000, 48000) < 1e-3f, "pedal release ends note");
}
static void testDuckBeat() {
    ss::SubEngine e; ss::Params p = steady(); p.duckTrig = ss::DuckBeat; p.duckDepth = 1.f; p.duckStepBeats = 1.f;
    p.duckSteps = 4; p.duckMask = 0xF; p.duckLen = 0.5f; p.duckAttackMs = 0.1f; e.prepare(SR); e.setParams(p);
    float pts[ss::kCurvePoints], table[ss::kDuckTable]; ss::shapePoints(ss::Linear, pts); ss::buildDuckTable(pts, table);
    e.setDuckTable(table);
    e.noteOn(57, 1.f);
    const double bpm = 120.0; // 0.5 s per beat = 24000 samples
    e.setTransport(true, 0.0, bpm);
    auto o = render(e, 96000);
    // at each beat the volume is ~0 and recovers over half a beat (12000 samples)
    for (int b = 1; b < 4; ++b) {
        const int s = b * 24000;
        CHECK(rms(o, s + 20, s + 400) < 0.12f, "beat %d ducked: %.3f", b, rms(o, s + 20, s + 400));
        CHECK(rms(o, s + 6000, s + 6440) > 0.25f && rms(o, s + 6000, s + 6440) < 0.5f, "mid-recovery %.3f", rms(o, s + 6000, s + 6440));
        CHECK(rms(o, s + 14000, s + 20000) > 0.65f, "recovered %.3f", rms(o, s + 14000, s + 20000));
    }
    // mask: only step 0 and 2
    ss::SubEngine e2; p.duckMask = 0x5; e2.prepare(SR); e2.setParams(p); e2.setDuckTable(table); e2.noteOn(57, 1.f); e2.setTransport(true, 0.0, bpm);
    auto o2 = render(e2, 96000);
    CHECK(rms(o2, 24000 + 20, 24000 + 400) > 0.6f, "step 1 not ducked");
    CHECK(rms(o2, 48000 + 20, 48000 + 400) < 0.12f, "step 2 ducked");
    // stopped: no ducking
    ss::SubEngine e3; e3.prepare(SR); e3.setParams(p); e3.setDuckTable(table); e3.noteOn(57, 1.f); e3.setTransport(false, 0.0, bpm);
    auto o3 = render(e3, 48000);
    CHECK(rms(o3, 20, 400) > 0.5f, "no duck while stopped");
}
static void testDuckMidi() {
    ss::SubEngine e; ss::Params p = steady(); p.duckTrig = ss::DuckMidi; p.duckDepth = 0.8f; p.duckLen = 1.f; p.duckStepBeats = 1.f;
    p.duckAttackMs = 0.1f; e.prepare(SR); e.setParams(p); e.setTransport(true, 0.0, 120.0);
    e.noteOn(57, 1.f);
    auto a = render(e, 4800);
    e.duckTrigger();
    auto b = render(e, 24000);
    CHECK(rms(a, 2000, 4800) > 0.6f, "before trigger");
    CHECK(rms(b, 50, 300) < 0.35f, "ducked after trigger %.3f", rms(b, 50, 300));
    CHECK(rms(b, 20000, 24000) > 0.6f, "recovered after beat %.3f", rms(b, 20000, 24000));
}
static void testDrive() {
    for (int t = 0; t < ss::kNumDrives; ++t) {
        ss::SubEngine e; ss::Params p = steady(); p.drive = 1.f; p.driveType = t; p.toneHz = 18000.f; e.prepare(SR); e.setParams(p);
        e.noteOn(36, 1.f);
        auto o = render(e, 48000);
        float mx = 0; bool bad = false; for (float v : o) { mx = std::max(mx, std::fabs(v)); if (!(v == v)) bad = true; }
        CHECK(!bad && mx <= 1.0f && mx > 0.3f, "drive type %d peak %.3f", t, mx);
    }
}
static void testBlockIndependence() {
    ss::Params p = steady(); p.wave = ss::Saw; p.drive = 0.5f; p.pitchAmt = 12; p.click = 0.5f; p.harm = 0.4f; p.toneHz = 2000;
    p.duckTrig = ss::DuckBeat; p.duckDepth = 0.7f; p.duckMask = 0xF; p.duckSteps = 4;
    std::vector<float> ref;
    for (int block : { 1, 7, 64, 480, 4096 }) {
        ss::SubEngine e; e.prepare(SR); e.setParams(p); e.setTransport(true, 0.0, 128.0);
        e.noteOn(31, 0.8f);
        std::vector<float> out(24000);
        // transport is advanced by the caller per sub-block, as the plug-in does
        for (int i = 0; i < 24000; i += block) {
            const int n = std::min(block, 24000 - i);
            e.setTransport(true, i * 128.0 / (60.0 * SR), 128.0);
            e.process(out.data() + i, n);
        }
        if (ref.empty()) ref = out;
        else { double d = 0; for (size_t i = 0; i < out.size(); ++i) d = std::max(d, (double) std::fabs(out[i] - ref[i])); CHECK(d < 0.03, "block %d differs by %g", block, d); }
    }
}
static void testFuzz() {
    std::mt19937 rng(42);
    auto R = [&](float a, float b) { return std::uniform_real_distribution<float>(a, b)(rng); };
    ss::SubEngine e; e.prepare(SR);
    for (int it = 0; it < 400; ++it) {
        ss::Params p;
        p.wave = (int) (rng() % ss::kNumWaves); p.transpose = R(-24, 24); p.fine = R(-100, 100); p.glideMode = (int) (rng() % 3);
        p.glideMs = R(0, 1000); p.legatoEnv = rng() & 1; p.pitchAmt = R(0, 48); p.pitchTimeMs = R(5, 500); p.pitchCurve = R(0, 1);
        p.attackMs = R(0, 500); p.decayMs = R(10, 4000); p.sustain = R(0, 1); p.releaseMs = R(5, 4000);
        p.click = R(0, 1); p.clickTone = R(0, 1); p.harm = R(0, 1); p.driveType = (int) (rng() % ss::kNumDrives); p.drive = R(0, 1);
        p.driveMix = R(0, 1); p.toneHz = R(20, 20000); p.hpHz = R(5, 200); p.levelDb = R(-24, 12); p.velLevel = R(0, 1); p.velPunch = R(0, 1);
        p.duckTrig = (int) (rng() % 3); p.duckDepth = R(0, 1); p.duckStepBeats = R(0.0625f, 2); p.duckSteps = 1 + (int) (rng() % 16);
        p.duckMask = (uint32_t) rng() & 0xFFFF; p.duckLen = R(0.1f, 4); p.duckAttackMs = R(0.1f, 50); p.duckFreeRun = rng() & 1;
        p.seqOn = rng() & 1; p.seqStepBeats = R(0.03f, 1); p.seqSteps = 1 + (int) (rng() % 16); p.seqGate = R(0.05f, 1); p.seqSlideMs = R(0, 1000);
        p.seqAccent = R(0, 1); p.seqNormal = R(0, 1); p.seqPreview = rng() & 1; p.seqOnMask = (uint32_t) rng() & 0xFFFF; p.seqSlideMask = (uint32_t) rng() & 0xFFFF;
        p.seqAccMask = (uint32_t) rng() & 0xFFFF; for (auto& sn : p.seqNote) sn = (int8_t) (-24 + (int) (rng() % 49));
        e.setParams(p); e.setTransport(rng() & 1, R(0, 1000), R(40, 240));
        if (rng() % 3 == 0) e.noteOn(12 + (int) (rng() % 60), R(0, 1)); else if (rng() % 3 == 0) e.noteOff(12 + (int) (rng() % 60));
        if (rng() % 7 == 0) e.duckTrigger();
        e.setPitchBend(R(-1, 1));
        auto o = render(e, 1 + (int) (rng() % 2000), 1 + (int) (rng() % 512));
        for (float v : o) { CHECK(v == v && std::fabs(v) <= 1.0001f, "fuzz it %d value %g", it, v); if (!(v == v) || std::fabs(v) > 1.0001f) return; }
    }
}
// render with the host transport advancing (120 bpm), as the plug-in does per block
static std::vector<float> renderPlaying(ss::SubEngine& e, int n, double& ppq, double bpm = 120.0, int block = 256) {
    std::vector<float> out((size_t) n);
    for (int i = 0; i < n; i += block) {
        const int len = std::min(block, n - i);
        e.setTransport(true, ppq, bpm);
        e.process(out.data() + i, len);
        ppq += len * bpm / (60.0 * SR);
    }
    return out;
}
static ss::Params seqParams() {
    ss::Params p = steady();
    p.seqOn = true; p.seqStepBeats = 0.5f; p.seqSteps = 4; p.seqGate = 0.9f; p.seqSlideMs = 40.f;
    p.seqOnMask = 0x7; p.seqSlideMask = 0x4; p.seqAccMask = 0x1;
    p.seqNote[0] = 0; p.seqNote[1] = 12; p.seqNote[2] = 7; p.seqNote[3] = 0;
    return p;
}
static void testSeq() {
    {   // pitches follow the pattern, slides land on target, rests go quiet, pattern loops
        ss::SubEngine e; ss::Params p = seqParams(); e.prepare(SR); e.setParams(p);
        e.noteOn(33, 1.f);
        double ppq = 0.0;
        auto o = renderPlaying(e, 96000, ppq);
        CHECK(std::fabs(freqOf(o, 2000, 10000) - midiToHz(33)) < 1.0, "step 0 root %.2f", freqOf(o, 2000, 10000));
        CHECK(std::fabs(freqOf(o, 14000, 22000) - midiToHz(45)) < 2.0, "step 1 octave %.2f", freqOf(o, 14000, 22000));
        CHECK(std::fabs(freqOf(o, 31000, 34500) - midiToHz(40)) < 2.0, "step 2 slide target %.2f", freqOf(o, 31000, 34500));
        CHECK(rms(o, 42000, 47500) < 0.01f, "rest is silent %.4f", rms(o, 42000, 47500));
        CHECK(std::fabs(freqOf(o, 50000, 58000) - midiToHz(33)) < 1.0, "loops back to step 0");
        CHECK(e.seqPlayStep.load() >= -1 && e.seqPlayStep.load() < 4, "play step in range");
        // the slide is continuous: no gap in the signal between step 1 and step 2
        CHECK(rms(o, 23500, 24500) > 0.3f, "tied slide keeps ringing %.3f", rms(o, 23500, 24500));
    }
    {   // a slide glides in across a rest: the note is held through the rest, then slides to the target
        ss::SubEngine e; ss::Params p = seqParams(); e.prepare(SR);
        p.seqGate = 0.3f; p.seqSlideMs = 10.f; p.seqSteps = 4; p.seqOnMask = 0x5; p.seqSlideMask = 0x4;
        p.seqNote[0] = 0; p.seqNote[2] = 7; e.setParams(p);
        e.noteOn(33, 1.f);
        double ppq = 0.0;
        auto o = renderPlaying(e, 60000, ppq);
        CHECK(rms(o, 15000, 23000) > 0.3f, "held through the rest %.3f", rms(o, 15000, 23000));
        CHECK(std::fabs(freqOf(o, 25500, 27500) - midiToHz(40)) < 3.0, "slid across the rest %.2f", freqOf(o, 25500, 27500));
        CHECK(rms(o, 33000, 36000) < 0.01f, "released after the slide note's gate");
    }
    {   // the key sets the root: an octave up plays an octave up; no key = silence; key up stops
        ss::SubEngine e; ss::Params p = seqParams(); e.prepare(SR); e.setParams(p);
        double ppq = 0.0;
        auto o = renderPlaying(e, 12000, ppq);
        CHECK(rms(o, 0, 12000) < 1e-4f, "no key, no sound");
        e.noteOn(45, 1.f);
        ppq = 2.0;                                              // jump to a step boundary
        o = renderPlaying(e, 12000, ppq);
        CHECK(std::fabs(freqOf(o, 2000, 10000) - midiToHz(45)) < 2.0, "root follows key");
        e.noteOff(45);
        o = renderPlaying(e, 24000, ppq);
        CHECK(rms(o, 12000, 24000) < 0.01f, "key up silences the sequencer");
    }
    {   // stopped host: silent unless preview is on, then it runs by itself
        ss::SubEngine e; ss::Params p = seqParams(); e.prepare(SR); e.setParams(p);
        e.noteOn(33, 1.f);
        e.setTransport(false, 0.0, 120.0);
        auto o = render(e, 12000);
        CHECK(rms(o, 0, 12000) < 1e-4f, "stopped, no preview");
        p.seqPreview = true; e.setParams(p);
        o = render(e, 24000);
        CHECK(rms(o, 2000, 10000) > 0.2f, "preview runs while stopped");
    }
    {   // bit-identical to plain playing when the sequencer is off
        ss::Params p = steady(); p.click = 0.3f;
        ss::SubEngine a, b; a.prepare(SR); b.prepare(SR); a.setParams(p);
        p.seqNote[1] = 5; p.seqOnMask = 0xFF; b.setParams(p);        // pattern data present but seqOn = false
        a.noteOn(30, 0.8f); b.noteOn(30, 0.8f);
        CHECK(render(a, 9000) == render(b, 9000), "seq off leaves the voice untouched");
    }
}
static void testDeterministic() {
    ss::Params p = steady(); p.click = 0.7f; p.drive = 0.4f;
    std::vector<float> a, b;
    for (int k = 0; k < 2; ++k) { ss::SubEngine e; e.prepare(SR); e.setParams(p); e.noteOn(30, 0.9f); (k ? b : a) = render(e, 9000); }
    CHECK(a == b, "same input same output");
}
static void testCurves() {
    float pts[ss::kCurvePoints], t[ss::kDuckTable];
    for (int s = 0; s < ss::kNumShapes; ++s) {
        ss::shapePoints(s, pts); ss::buildDuckTable(pts, t);
        CHECK(t[0] > 0.9f || s == ss::Custom, "shape %d starts ducked %.2f", s, t[0]);
        CHECK(t[ss::kDuckTable - 1] == 0.f, "shape %d ends at zero", s);
        for (float v : t) CHECK(v >= 0.f && v <= 1.f, "range");
    }
}

int main() {
    testPitch(); testWaves(); testPitchEnvelope(); testAmpEnvelope(); testGlide(); testHeldNoteReturn();
    testDuckBeat(); testDuckMidi(); testDrive(); testBlockIndependence(); testFuzz(); testSeq(); testDeterministic(); testCurves();
    if (failures) { std::printf("%d check(s) FAILED\n", failures); return 1; }
    std::printf("all engine tests passed\n");
    return 0;
}
