// JUCE-free tests for the Drift Generator engine.
#include "Engine/DriftEngine.h"
#include <cstdio>
#include <cmath>
#include <map>
#include <set>
#include <memory>
#include <algorithm>
#include <tuple>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

using namespace dg;

struct Rec { double beat; int type, ch, note, vel, loop; bool operator<(const Rec& o) const { return std::tie(ch, note, type, beat) < std::tie(o.ch, o.note, o.type, o.beat); } };

// Runs the scheduler over [0, beats) in blocks of `block` samples at the given bpm, returns events as absolute beats.
static std::vector<Rec> run(const Settings& s, double beats, int block, double bpm = 120.0, double sr = 48000.0, bool flush = true) {
    std::vector<Rec> r;
    Scheduler sch;
    const double bps = bpm / 60.0 / sr;
    auto list = std::make_unique<EventList>();
    double pos = 0;
    while (pos < beats) {
        list->clear();
        sch.process(s, pos, bps, block, true, *list);
        for (int i = 0; i < list->n; ++i) {
            const auto& e = list->e[i];
            r.push_back({ pos + e.sampleOffset * bps, (int) e.type, (int) e.channel, (int) e.note, (int) e.velocity, (int) e.loop });
        }
        pos += block * bps;
    }
    if (flush) { list->clear(); sch.allOff(0, *list); for (int i = 0; i < list->n; ++i) r.push_back({ pos, 0, (int) list->e[i].channel, (int) list->e[i].note, 0, 0 }); }
    return r;
}

static Settings base() {
    Settings s; s.seed = 42;
    for (auto& l : s.loops) { l.density = 1.f; l.depth = 0.f; l.drift = 0.f; l.velVar = 0.f; }
    return s;
}

static void testScales() {
    CHECK(degreeToSemitones(0, 0) == 0 && degreeToSemitones(0, 2) == 4 && degreeToSemitones(0, 7) == 12);
    CHECK(degreeToSemitones(0, -1) == -1 && degreeToSemitones(0, -7) == -12 && degreeToSemitones(0, -8) == -13);
    CHECK(degreeToSemitones(7, 5) == 12 && degreeToSemitones(7, -1) == -3);   // major pentatonic
    for (int i = 0; i < kNumScales; ++i) { CHECK(scaleSize(i) >= 5 && scaleSize(i) <= 7); CHECK(scaleIntervals(i)[0] == 0); }
}

static void testEuclid() {
    for (int len = 1; len <= 32; ++len)
        for (int p = 0; p <= len; ++p)
            for (int rot = 0; rot < len; ++rot) {
                int hits = 0;
                for (int i = 0; i < len; ++i) hits += euclidHit(p, len, rot, i);
                CHECK(hits == p);
            }
    // E(3,8) is the tresillo: x..x..x.
    CHECK(euclidHit(3, 8, 0, 0) && euclidHit(3, 8, 0, 3) && euclidHit(3, 8, 0, 6) && !euclidHit(3, 8, 0, 1));
    // rotation shifts the pattern cyclically
    for (int i = 0; i < 8; ++i) CHECK(euclidHit(3, 8, 2, (i + 2) % 8) == euclidHit(3, 8, 0, i));
    CHECK(!euclidHit(0, 8, 0, 0));
}

static void testField() {
    LoopSettings L; L.length = 16; L.density = 1.f; L.depth = 1.f; L.shape = 1;   // ramp up
    CHECK(fieldProbability(L, 0, 1, 0) < fieldProbability(L, 15, 1, 0));
    L.shape = 3;  // arch peaks in the middle
    CHECK(fieldProbability(L, 8, 1, 0) > fieldProbability(L, 0, 1, 0));
    L.density = 0.f; for (int i = 0; i < 16; ++i) CHECK(fieldProbability(L, i, 1, 0) == 0.f);
    L.density = 0.5f; L.depth = 0.f; L.shape = 0; for (int i = 0; i < 16; ++i) CHECK(std::fabs(fieldProbability(L, i, 1, 0) - 0.5f) < 1e-6f);
    L.euclidPulses = 4; L.euclidMix = 1.f;
    int ones = 0, zeros = 0;
    for (int i = 0; i < 16; ++i) { const float p = fieldProbability(L, i, 1, 0); ones += p == 1.f; zeros += p == 0.f; }
    CHECK(ones == 4 && zeros == 12);
    for (int sh = 0; sh < kNumShapes; ++sh) for (int i = 0; i < 64; ++i) { const float v = shapeValue(sh, i, 64, 9); CHECK(v >= 0.f && v <= 1.f); }
}

static void testDeterminism() {
    auto s = base();
    s.loops[0].density = 0.6f; s.loops[0].drift = 0.5f; s.loops[1].length = 5; s.loops[1].density = 0.5f;
    for (int i = 0; i < 200; ++i) {
        const auto a = evalStep(s, 0, i), b = evalStep(s, 0, i);
        CHECK(a.play == b.play && a.note == b.note && a.velocity == b.velocity);
    }
    auto s2 = s; s2.seed = 43; int diff = 0;
    for (int i = 0; i < 200; ++i) { const auto a = evalStep(s, 0, i), b = evalStep(s2, 0, i); diff += (a.play != b.play) || (a.play && a.note != b.note); }
    CHECK(diff > 20);
}

static void testLoopLengthsAndDrift() {
    auto s = base();
    for (auto& l : s.loops) l.on = false;
    s.loops[0].on = true; s.loops[0].length = 5; s.loops[0].density = 0.7f; s.loops[0].drift = 0.f;
    // drift 0: phrase repeats exactly every `length` steps
    for (int i = 0; i < 5; ++i) {
        const auto a = evalStep(s, 0, i);
        for (int c = 1; c < 12; ++c) { const auto b = evalStep(s, 0, i + c * 5); CHECK(a.play == b.play && (!a.play || a.note == b.note)); }
    }
    // drift 1: phrases differ between cycles
    s.loops[0].drift = 1.f; int diff = 0;
    for (int i = 0; i < 5; ++i) for (int c = 1; c < 12; ++c) { const auto a = evalStep(s, 0, i), b = evalStep(s, 0, i + c * 5); diff += (a.play != b.play) || (a.play && b.play && a.note != b.note); }
    CHECK(diff > 10);
    // phase offset rotates the phrase
    s.loops[0].drift = 0.f; auto t = s; t.loops[0].phase = 2;
    for (int i = 0; i < 5; ++i) { const auto a = evalStep(s, 0, i + 2), b = evalStep(t, 0, i); CHECK(a.play == b.play && (!a.play || a.note == b.note)); }
    // two loops with lengths 5 and 7 line up again only every 35 steps (same rate)
    auto u = base(); for (auto& l : u.loops) l.on = false;
    u.loops[0].on = u.loops[1].on = true; u.loops[0].length = 5; u.loops[1].length = 7; u.loops[0].rate = u.loops[1].rate = 1;
    for (int i = 0; i < 70; ++i) CHECK(evalStep(u, 0, i).play && evalStep(u, 1, i).play);
}

static void testPitchRange() {
    auto s = base(); s.scale = 0; s.root = 2; s.transpose = 0;
    for (auto& l : s.loops) { l.low = -3; l.high = 3; l.octave = 0; l.chordBias = 0.f; l.drift = 1.f; }
    std::set<int> pcs;
    for (int i = 0; i < 500; ++i) {
        const auto n = evalStep(s, 0, i);
        CHECK(n.play);
        const int semis = n.note - 60 - 2;
        CHECK(semis >= degreeToSemitones(0, -3) && semis <= degreeToSemitones(0, 3));
        pcs.insert(((n.note - 2) % 12 + 12) % 12);
    }
    const std::set<int> major = { 0, 2, 4, 5, 7, 9, 11 };
    for (int pc : pcs) CHECK(major.count(pc) == 1);
    CHECK(pcs.size() == 7);
    // chord bias raises the share of degrees 0/2/4
    auto share = [&](float bias) {
        auto t = s; for (auto& l : t.loops) l.chordBias = bias;
        int chord = 0;
        for (int i = 0; i < 4000; ++i) { const int pc = ((evalStep(t, 0, i).note - 62) % 12 + 12) % 12; chord += pc == 0 || pc == 4 || pc == 7; }
        return chord / 4000.f;
    };
    CHECK(share(1.f) > share(0.f) + 0.15f);
    // octave shift and clamping
    auto t = s; t.loops[0].octave = 3; t.transpose = 24; t.root = 11; for (int i = 0; i < 50; ++i) CHECK(evalStep(t, 0, i).note <= 127);
    auto u = s; u.loops[0].octave = -3; u.transpose = -24; for (int i = 0; i < 50; ++i) CHECK(evalStep(u, 0, i).note >= 0);
}

static void testDensityAndChance() {
    auto s = base();
    auto count = [&](float dens, float chance) {
        auto t = s; t.chance = chance; t.loops[0].density = dens; t.loops[0].drift = 1.f; int c = 0;
        for (int i = 0; i < 4000; ++i) c += evalStep(t, 0, i).play;
        return c;
    };
    CHECK(count(0.f, 1.f) == 0 && count(1.f, 0.f) == 0 && count(1.f, 1.f) == 4000);
    const int half = count(0.5f, 1.f); CHECK(half > 1800 && half < 2200);
    const int q = count(0.5f, 0.5f); CHECK(q > 800 && q < 1200);
    auto t = s; t.loops[0].on = false; CHECK(!evalStep(t, 0, 3).play);
}

static void testVelocityAndHumanize() {
    auto s = base(); s.loops[0].velocity = 100; s.loops[0].velVar = 0.f;
    CHECK(evalStep(s, 0, 1).velocity == 100);          // no variation
    s.loops[0].velVar = 1.f; s.humVel = 1.f; int lo = 127, hi = 1;
    for (int i = 0; i < 400; ++i) { const auto n = evalStep(s, 0, i); CHECK(n.velocity >= 1 && n.velocity <= 127); lo = std::min(lo, n.velocity); hi = std::max(hi, n.velocity); }
    CHECK(hi - lo > 30);
    s.humTime = 1.f;
    for (int i = 0; i < 400; ++i) { const auto n = evalStep(s, 0, i); CHECK(n.delayBeats >= 0.0 && n.delayBeats <= 0.5 * rateBeats(s.loops[0].rate) + 1e-9); }
    s.humTime = 0.f; CHECK(evalStep(s, 0, 4).delayBeats == 0.0);
}

static void testSchedulerBlockIndependence() {
    auto s = base();
    for (int i = 0; i < kNumLoops; ++i) { auto& l = s.loops[(size_t) i]; l.length = 3 + 4 * i; l.rate = i % 3; l.density = 0.6f; l.drift = 0.3f; l.noteLen = 1.5f + i; l.channel = 1 + i; l.shape = i; }
    s.humTime = 0.7f; s.humVel = 0.5f;
    auto trim = [](std::vector<Rec> v) { v.erase(std::remove_if(v.begin(), v.end(), [](const Rec& r) { return r.beat >= 56.0; }), v.end()); return v; };
    auto a = trim(run(s, 64.0, 512, 120.0, 48000.0, false)), b = trim(run(s, 64.0, 117, 120.0, 48000.0, false)), c = trim(run(s, 64.0, 4096, 120.0, 48000.0, false));
    std::sort(a.begin(), a.end()); std::sort(b.begin(), b.end()); std::sort(c.begin(), c.end());
    CHECK(!a.empty());
    // block-size jitter moves events by at most a sample; compare on a coarse grid via note/ch/type counts and times
    CHECK(a.size() == b.size() && a.size() == c.size());
    for (size_t i = 0; i < std::min(a.size(), b.size()); ++i) {
        CHECK(a[i].note == b[i].note && a[i].ch == b[i].ch && a[i].type == b[i].type);
        CHECK(std::fabs(a[i].beat - b[i].beat) < 2.0 / 24000.0 + 1e-9);
    }
    int ons = 0, offs = 0; for (auto& e : a) { ons += e.type == 1; offs += e.type == 0; }
    CHECK(ons >= offs && ons - offs <= kMaxPending);
}

static void testNoStuckNotes() {
    auto s = base();
    for (auto& l : s.loops) { l.density = 1.f; l.noteLen = 16.f; l.rate = 0; l.length = 16; l.low = 0; l.high = 0; }   // heavy overlap on one pitch
    Scheduler sch; auto list = std::make_unique<EventList>();
    std::map<std::pair<int, int>, int> on;
    const double bps = 2.0 / 48000.0;
    double pos = 0;
    for (int b = 0; b < 400; ++b) {
        list->clear(); sch.process(s, pos, bps, 480, true, *list); pos += 480 * bps;
        for (int i = 0; i < list->n; ++i) {
            auto& n = on[{ list->e[i].channel, list->e[i].note }];
            if (list->e[i].type == Event::NoteOn) { n += 1; CHECK(n == 1); }   // same pitch is released before it is retriggered
            else { n -= 1; CHECK(n == 0); }
        }
    }
    CHECK(sch.numSounding() <= kMaxPending);
    // inactive: nothing new starts, and the remaining notes end naturally
    for (int b = 0; b < 400; ++b) {
        list->clear(); sch.process(s, pos, bps, 480, false, *list); pos += 480 * bps;
        for (int i = 0; i < list->n; ++i) CHECK(list->e[i].type == Event::NoteOff);
    }
    CHECK(sch.numSounding() == 0);
    // allOff
    list->clear(); sch.process(s, pos, bps, 480, true, *list); pos += 480 * bps;
    list->clear(); sch.allOff(5, *list);
    CHECK(list->n >= 1 && sch.numSounding() == 0);
    for (int i = 0; i < list->n; ++i) CHECK(list->e[i].type == Event::NoteOff && list->e[i].sampleOffset == 5);
}

static void testOrdering() {
    auto s = base();
    for (auto& l : s.loops) { l.rate = 0; l.noteLen = 0.5f; }
    Scheduler sch; auto list = std::make_unique<EventList>();
    const double bps = 1.0 / 24000.0; double pos = 0;
    for (int b = 0; b < 200; ++b) {
        list->clear(); sch.process(s, pos, bps, 1000, true, *list); pos += 1000 * bps;
        for (int i = 1; i < list->n; ++i) CHECK(list->e[i - 1].sampleOffset <= list->e[i].sampleOffset);
        for (int i = 0; i < list->n; ++i) CHECK(list->e[i].sampleOffset >= 0 && list->e[i].sampleOffset < 1000);
    }
}

static uint32_t be32(const std::vector<uint8_t>& v, size_t i) { return (uint32_t) v[i] << 24 | (uint32_t) v[i + 1] << 16 | (uint32_t) v[i + 2] << 8 | v[i + 3]; }

static void testExport() {
    auto s = base();
    for (auto& l : s.loops) l.on = false;
    s.loops[0].on = true; s.loops[0].length = 4; s.loops[0].rate = 2; s.loops[0].noteLen = 1.f; s.loops[0].channel = 3;
    const auto m = exportMidi(s, 2, 90.0);
    CHECK(m.size() > 30 && m[0] == 'M' && m[1] == 'T' && m[2] == 'h' && m[3] == 'd');
    CHECK(be32(m, 4) == 6 && m[9] == 0 && m[11] == 1 && m[12] == 0x01 && m[13] == 0xE0);   // format 0, 1 track, 480 ppq
    CHECK(m[14] == 'M' && m[15] == 'T' && m[16] == 'r' && m[17] == 'k');
    CHECK(be32(m, 18) == m.size() - 22);
    CHECK(m[m.size() - 3] == 0xFF && m[m.size() - 2] == 0x2F && m[m.size() - 1] == 0x00);
    // walk the track and count channel-3 note-ons / offs, check total length is 2 bars = 3840 ticks
    size_t i = 22; uint32_t tick = 0; int ons = 0, offs = 0; uint8_t run = 0;
    while (i < m.size()) {
        uint32_t d = 0; uint8_t b;
        do { b = m[i++]; d = (d << 7) | (b & 0x7f); } while (b & 0x80);
        tick += d;
        uint8_t st = m[i];
        if (st == 0xFF) { const uint8_t len = m[i + 2]; i += 3 + len; if (m[i - 3 - len + 1] == 0x2F) break; continue; }
        if (st & 0x80) { run = st; ++i; } else st = run;
        const uint8_t type = st & 0xF0;
        if (type == 0x90) { CHECK((st & 0x0F) == 2); ++ons; i += 2; }
        else if (type == 0x80) { CHECK((st & 0x0F) == 2); ++offs; i += 2; }
        else CHECK(false);
    }
    CHECK(ons == 8 && offs == 8);   // quarter-note steps, density 1: 4 per bar
    CHECK(tick == 3840);
    const auto m2 = exportMidi(s, 2, 90.0); CHECK(m == m2);
    CHECK(exportMidi(s, 4, 90.0).size() > m.size());
}

int main() {
    testScales(); testEuclid(); testField(); testDeterminism(); testLoopLengthsAndDrift(); testPitchRange();
    testDensityAndChance(); testVelocityAndHumanize(); testSchedulerBlockIndependence(); testNoStuckNotes();
    testOrdering(); testExport();
    if (failures) { std::printf("%d check(s) failed\n", failures); return 1; }
    std::printf("all drift-generator engine tests passed\n");
    return 0;
}
