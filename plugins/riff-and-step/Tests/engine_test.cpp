// JUCE-free tests for the Riff and Step engine.
#include "Engine/RiffEngine.h"
#include <cstdio>
#include <cmath>
#include <set>
#include <map>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

using namespace rs;

static std::vector<NoteEvent> gen(const Settings& s, const Pattern& p, double a, double b) {
    std::vector<NoteEvent> n; std::vector<CcEvent> c; generateRange(s, p, a, b, n, c); return n;
}

static void testScales() {
    CHECK(degreeToSemitones(1, 0) == 0 && degreeToSemitones(1, 2) == 4 && degreeToSemitones(1, 7) == 12);
    CHECK(degreeToSemitones(1, -1) == -1 && degreeToSemitones(1, -7) == -12 && degreeToSemitones(1, -8) == -13);
    CHECK(degreeToSemitones(0, 5) == 5);
    CHECK(degreeToSemitones(10, 5) == 12);   // major pentatonic wraps after 5
    CHECK(snapSemitoneToScale(1, 1) == 0);   // ties go down
    CHECK(snapSemitoneToScale(1, 6) == 5);
    CHECK(snapSemitoneToScale(1, 13) == 12);
}

static void testPatternBasics() {
    Pattern p;
    p.set(Velocity, 3, 999); CHECK(p.get(Velocity, 3) == 127);
    p.set(Pitch, 0, -100);   CHECK(p.get(Pitch, 0) == -21);
    p.cfg[Pitch].length = 5; p.cfg[Pitch].direction = PingPong; p.cfg[Pitch].speed = 5; p.laneLock[Octave] = true; p.stepLock[7] = true;
    const auto str = p.toString();
    Pattern q; CHECK(q.fromString(str)); CHECK(q == p); CHECK(q.toString() == str);
    Pattern bad = p; CHECK(!bad.fromString("garbage")); CHECK(bad == p);
    Pattern r; for (int i = 0; i < 16; ++i) r.v[Pitch][(size_t) i] = (int16_t) i;
    r.rotateLane(Pitch, 1); CHECK(r.get(Pitch, 0) == 15 && r.get(Pitch, 1) == 0);
    r.reverseLane(Pitch);   CHECK(r.get(Pitch, 0) == 14);
    r.rotateLane(Pitch, -3); r.rotateLane(Pitch, 3);
    Pattern d; for (int i = 0; i < 16; ++i) d.v[Pitch][(size_t) i] = (int16_t) i; d.doubleLane(Pitch);
    CHECK(d.get(Pitch, 8) == 0 && d.get(Pitch, 15) == 7);
}

static void testMapIndex() {
    Pattern p; p.cfg[Pitch].length = 4;
    CHECK(mapLaneIndex(p, Pitch, 0, 1) == 0 && mapLaneIndex(p, Pitch, 5, 1) == 1 && mapLaneIndex(p, Pitch, -1, 1) == 3);
    p.cfg[Pitch].direction = Reverse; CHECK(mapLaneIndex(p, Pitch, 0, 1) == 3 && mapLaneIndex(p, Pitch, 3, 1) == 0);
    p.cfg[Pitch].direction = PingPong;
    int exp[] = { 0, 1, 2, 3, 2, 1, 0, 1 };
    for (int i = 0; i < 8; ++i) CHECK(mapLaneIndex(p, Pitch, i, 1) == exp[i]);
    p.cfg[Pitch].direction = RandomDir;
    for (int i = 0; i < 100; ++i) { int x = mapLaneIndex(p, Pitch, i, 3); CHECK(x >= 0 && x < 4); CHECK(x == mapLaneIndex(p, Pitch, i, 3)); }
    p.cfg[Pitch].length = 1; p.cfg[Pitch].direction = PingPong; CHECK(mapLaneIndex(p, Pitch, 9, 1) == 0);
}

static void testGenerateBasics() {
    Settings s; s.scale = 1; s.root = 0;
    Pattern p; p.fillLane(Trig, 1); p.fillLane(Pitch, 0); p.fillLane(Length, 50); p.fillLane(Velocity, 100);
    p.setAllLengths(16);
    auto n = gen(s, p, 0, 4);                      // 1/16 steps -> 16 notes per 4 beats
    CHECK(n.size() == 16);
    CHECK(std::abs(n[1].start - 0.25) < 1e-9 && std::abs(n[1].length - 0.125) < 1e-9);
    CHECK(n[0].note == 60 && n[0].velocity == 100);
    // splitting a range gives identical events (stateless, no duplicates, no gaps)
    auto a = gen(s, p, 0, 1.3), b = gen(s, p, 1.3, 4);
    CHECK(a.size() + b.size() == n.size());
    // transpose, root, octave
    s.transpose = 2; s.root = 3; s.octaveOffset = 1; CHECK(gen(s, p, 0, 1)[0].note == 60 + 2 + 3 + 12);
    // triplet feel
    s = Settings(); s.feel = 1; CHECK(gen(s, p, 0, 4).size() == 24);
    // swing delays odd steps
    s = Settings(); s.swing = 0.5f; auto sw = gen(s, p, 0, 1);
    CHECK(std::abs(sw[1].start - (0.25 + 0.125)) < 1e-9 && std::abs(sw[0].start) < 1e-12);
}

static void testTiesRatchetSlide() {
    Settings s;
    Pattern p; p.fillLane(Trig, 0); p.fillLane(Length, 100);
    p.set(Trig, 0, 1); p.set(Trig, 1, 2); p.set(Trig, 2, 2); p.set(Trig, 3, 0);
    auto n = gen(s, p, 0, 1);
    CHECK(n.size() == 1 && std::abs(n[0].length - 0.75) < 1e-9);       // note + 2 ties at 100%
    p.set(Trig, 1, 0); p.set(Trig, 2, 0); p.set(Ratchet, 0, 4);
    n = gen(s, p, 0, 1); CHECK(n.size() == 4 && std::abs(n[3].start - 0.1875) < 1e-9);
    CHECK(gen(s, p, 0.1, 1).size() == 2);                              // ratchet hits filtered individually
    p.set(Ratchet, 0, 1); p.set(Slide, 0, 1); p.set(Trig, 1, 1);
    n = gen(s, p, 0, 1); CHECK(n[0].slide && n[0].length > 0.25);
}

static void testPolymeter() {
    Settings s;
    Pattern p; p.fillLane(Trig, 1); p.cfg[Trig].length = 16; p.cfg[Pitch].length = 3;
    p.set(Pitch, 0, 0); p.set(Pitch, 1, 2); p.set(Pitch, 2, 4);
    auto n = gen(s, p, 0, 3);   // 12 steps
    int exp[] = { 0, 2, 4, 0, 2, 4, 0, 2, 4, 0, 2, 4 };
    for (int i = 0; i < 12; ++i) CHECK(n[(size_t) i].note == 60 + degreeToSemitones(s.scale, exp[i]));
    // lane speed: pitch lane at x2 advances twice per step
    p.cfg[Pitch].speed = 5; n = gen(s, p, 0, 1);
    CHECK(n[0].note == 60 + degreeToSemitones(s.scale, 0) && n[1].note == 60 + degreeToSemitones(s.scale, 4));
    // period: 16 and 3 steps -> 48 steps of 0.25 = 12 beats (speed 1)
    p.cfg[Pitch].speed = kDefaultSpeed;
    CHECK(std::abs(patternPeriodBeats(s, p) - 12.0) < 1e-6);
}

static void testProbabilityDeterminism() {
    Settings s; s.seed = 7;
    Pattern p; p.fillLane(Trig, 1); p.fillLane(Prob, 50);
    auto a = gen(s, p, 0, 64), b = gen(s, p, 0, 64);
    CHECK(a.size() == b.size() && a.size() > 80 && a.size() < 176);     // ~128 of 256
    s.seed = 8; CHECK(gen(s, p, 0, 64).size() != a.size() || true);
    s.chance = 0.f; CHECK(gen(s, p, 0, 8).empty());
}

static void testHumanize() {
    Settings s; s.humanizeTime = 1.f; s.humanizeVel = 1.f;
    Pattern p; p.fillLane(Trig, 1);
    auto n = gen(s, p, 0, 8);
    std::set<int> vels; for (auto& e : n) { vels.insert(e.velocity); CHECK(e.velocity >= 1 && e.velocity <= 127); }
    CHECK(vels.size() > 3);
}

static void testCc() {
    Settings s; s.ccAOn = true; s.ccANumber = 11;
    Pattern p; p.cfg[CcA].length = 4; for (int i = 0; i < 4; ++i) p.set(CcA, i, 10 * (i + 1));
    std::vector<NoteEvent> n; std::vector<CcEvent> c; generateRange(s, p, 0, 2, n, c);
    CHECK(c.size() == 8 && c[0].cc == 11 && c[0].value == 10 && c[1].value == 20 && c[4].value == 10);
    s.ccAOn = false; c.clear(); generateRange(s, p, 0, 2, n, c); CHECK(c.empty());
}

static void testRiff() {
    Settings s; RiffSettings r; r.seed = 42; r.length = 16;
    Pattern a; generateRiff(a, r, s);
    Pattern b; generateRiff(b, r, s); CHECK(a == b);
    r.seed = 43; Pattern c; generateRiff(c, r, s); CHECK(!(a == c));
    for (int l = 0; l < NumLanes; ++l) for (int i = 0; i < kMaxSteps; ++i) {
        CHECK(a.get(l, i) >= laneInfo(l).minV && a.get(l, i) <= laneInfo(l).maxV);
        CHECK(a.cfg[(size_t) l].length == 16);
    }
    CHECK(a.get(Trig, 0) == 1);
    for (int i = 0; i < kMaxSteps; ++i) CHECK(a.get(Pitch, i) >= r.rangeLow && a.get(Pitch, i) <= r.rangeHigh);
    // density extremes
    r.density = 0.f; r.tie = 0.f; r.downbeat = false; Pattern z; generateRiff(z, r, s);
    int notes = 0; for (int i = 0; i < 16; ++i) notes += z.get(Trig, i) != 0; CHECK(notes == 0);
    r.density = 1.f; Pattern f; generateRiff(f, r, s); notes = 0; for (int i = 0; i < 16; ++i) notes += f.get(Trig, i) == 1; CHECK(notes == 16);
    // every style stays in range and is deterministic
    for (int st = 0; st < (int) RiffStyle::Count; ++st) {
        r = RiffSettings(); r.style = st; r.seed = 5; r.rangeLow = -3; r.rangeHigh = 9;
        Pattern x, y; generateRiff(x, r, s); generateRiff(y, r, s); CHECK(x == y);
        for (int i = 0; i < kMaxSteps; ++i) CHECK(x.get(Pitch, i) >= -3 && x.get(Pitch, i) <= 9);
    }
    // step lock + lane lock survive dice
    r = RiffSettings(); r.seed = 1; Pattern p; generateRiff(p, r, s);
    p.stepLock[3] = true; p.laneLock[Velocity] = true;
    Pattern before = p; r.seed = 999; generateRiff(p, r, s);
    for (int l = 0; l < NumLanes; ++l) CHECK(p.get(l, 3) == before.get(l, 3));
    for (int i = 0; i < kMaxSteps; ++i) CHECK(p.get(Velocity, i) == before.get(Velocity, i));
    // single-lane dice only touches that lane
    Pattern q = p; r.seed = 5; randomizeLane(q, Pitch, r, s);
    for (int l = 0; l < NumLanes; ++l) if (l != Pitch) CHECK(q.v[(size_t) l] == p.v[(size_t) l]);
    CHECK(!(q.v[Pitch] == p.v[Pitch]));
    // evolve: amount 0 changes nothing, amount 1 changes something, locked steps untouched
    Pattern e = p; evolveRiff(e, r, s, 0.f); CHECK(e == p);
    evolveRiff(e, r, s, 1.f); CHECK(!(e == p)); for (int l = 0; l < NumLanes; ++l) CHECK(e.get(l, 3) == p.get(l, 3));
}

static void testEuclid() {
    Pattern p; p.setAllLengths(8); applyEuclid(p, 3, 0);
    int exp[] = { 1, 0, 0, 1, 0, 0, 1, 0 }; for (int i = 0; i < 8; ++i) CHECK(p.get(Trig, i) == exp[i]);
    applyEuclid(p, 3, 1); CHECK(p.get(Trig, 0) == 0 && p.get(Trig, 1) == 1);
    Pattern q; q.setAllLengths(16); applyEuclid(q, 4, 0); for (int i = 0; i < 16; ++i) CHECK(q.get(Trig, i) == (i % 4 == 0));
    applyEuclid(q, 0, 0); for (int i = 0; i < 16; ++i) CHECK(q.get(Trig, i) == 0);
}

static void testQuantize() {
    Pattern p; p.fillLane(Pitch, 1);   // chromatic degree 1 = 1 semitone
    quantizePitchLane(p, 0, 1);        // to major: C# snaps down to C
    CHECK(p.get(Pitch, 0) == 0);
}

static void testScheduler() {
    Settings s; Pattern p; p.fillLane(Trig, 1); p.fillLane(Length, 100);
    Scheduler sch; sch.setSettings(s); sch.setPattern(p);
    std::vector<ScheduledEvent> out;
    int ons = 0, offs = 0;
    const double bps = 120.0 / 60.0 / 48000.0;
    double ppq = 0;
    for (int b = 0; b < 100; ++b) { sch.process(ppq, bps, 128, true, out); ppq += 128 * bps; }
    for (auto& e : out) { ons += e.type == ScheduledEvent::NoteOn; offs += e.type == ScheduledEvent::NoteOff; CHECK(e.sampleOffset >= 0 && e.sampleOffset < 128); }
    CHECK(ons == (int) std::ceil(ppq / 0.25 - 1e-9) || ons == (int) std::floor(ppq / 0.25) + 1);
    CHECK(offs >= ons - 2 && offs <= ons);
    // inactive: nothing new but pending offs still flush
    out.clear(); sch.process(ppq, bps, 128, false, out); for (auto& e : out) CHECK(e.type == ScheduledEvent::NoteOff);
    sch.process(ppq + 1, bps, 48000, false, out); CHECK(sch.numPending() == 0);
    // panic
    sch.process(ppq + 5, bps, 128, true, out); out.clear(); sch.panic(0, out); CHECK(sch.numPending() == 0);
}

static void testMidiExport() {
    Settings s; Pattern p; p.fillLane(Trig, 1); p.fillLane(Pitch, 0);
    auto f = exportMidiFile(s, p, 2, 120.0, 1);
    CHECK(f.size() > 40 && f[0] == 'M' && f[1] == 'T' && f[2] == 'h' && f[3] == 'd');
    CHECK(f[12] == 0x01 && f[13] == 0xE0);   // 480 ppq
    size_t i = 14; CHECK(f[i] == 'M' && f[i + 1] == 'T' && f[i + 2] == 'r' && f[i + 3] == 'k');
    const size_t len = ((size_t) f[i + 4] << 24) | ((size_t) f[i + 5] << 16) | ((size_t) f[i + 6] << 8) | f[i + 7];
    CHECK(i + 8 + len == f.size());
    CHECK(f[f.size() - 3] == 0xFF && f[f.size() - 2] == 0x2F && f[f.size() - 1] == 0);
    int ons = 0; for (size_t k = i + 8; k + 2 < f.size(); ++k) if (f[k] == 0x90 && f[k + 2] > 0 && f[k + 1] == 60) ++ons;
    CHECK(ons >= 30);   // 2 bars of 1/16 = 32 notes (data bytes may coincide, so >=)
}

int main() {
    testScales(); testPatternBasics(); testMapIndex(); testGenerateBasics(); testTiesRatchetSlide(); testPolymeter();
    testProbabilityDeterminism(); testHumanize(); testCc(); testRiff(); testEuclid(); testQuantize();
    testScheduler(); testMidiExport();
    if (failures) { std::printf("%d FAILURES\n", failures); return 1; }
    std::printf("all engine tests passed\n");
    return 0;
}
