// Engine tests (no JUCE).
#include "Engine/ArpEngine.h"
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>

using namespace arp;

static int failures = 0, checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

struct Ev { long at; bool on; int note, vel; };

struct Rig {
    Engine e; Settings s; EventList out;
    double inc = 0.001;          // 1000 samples per step
    bool host = false; double pos = 0.0; double window = 0.0;
    long time = 0;
    std::vector<Ev> log;
    std::vector<InEvent> pending;

    void key(int note, int vel = 90, int offset = 0) { pending.push_back({ InEvent::NoteOn, offset, note, vel }); }
    void up(int note, int offset = 0) { pending.push_back({ InEvent::NoteOff, offset, note, 0 }); }
    void pedal(bool d) { pending.push_back({ InEvent::Sustain, 0, d ? 1 : 0, 0 }); }
    void block(int n) {
        Clock c { host, pos, inc, window };
        out.clear();
        e.process(s, c, n, pending.data(), (int) pending.size(), out);
        pending.clear();
        for (int i = 0; i < out.n; ++i) {
            const auto& o = out.e[(size_t) i];
            CHECK(o.offset >= 0 && o.offset < n);
            log.push_back({ time + o.offset, o.on, o.note, o.velocity });
        }
        time += n; pos += n * inc;
    }
    void run(long samples, int blockSize = 128) {
        while (samples > 0) { const int n = (int) std::min<long>(samples, blockSize); block(n); samples -= n; }
    }
    std::vector<int> notes() const { std::vector<int> v; for (auto& x : log) if (x.on) v.push_back(x.note); return v; }
    std::vector<long> onTimes() const { std::vector<long> v; for (auto& x : log) if (x.on) v.push_back(x.at); return v; }
    int soundingCount() const { int n = 0; for (auto& x : log) n += x.on ? 1 : -1; return n; }
    void chord() { key(64); key(60); key(67); }
};

static std::vector<int> play(Mode m, Insert ins, int octaves, int count) {
    Rig r; r.s.mode = m; r.s.insert = ins; r.s.octaves = octaves; r.chord(); r.run(count * 1000);
    return r.notes();
}
using V = std::vector<int>;

static void testModes() {
    CHECK((play(Mode::Up, Insert::Off, 1, 4) == V{60, 64, 67, 60}));
    CHECK((play(Mode::Down, Insert::Off, 1, 4) == V{67, 64, 60, 67}));
    CHECK((play(Mode::UpDown, Insert::Off, 1, 6) == V{60, 64, 67, 64, 60, 64}));
    CHECK((play(Mode::Played, Insert::Off, 1, 4) == V{64, 60, 67, 64}));
    CHECK((play(Mode::Up, Insert::Off, 2, 6) == V{60, 64, 67, 72, 76, 79}));
    CHECK((play(Mode::Down, Insert::Off, 2, 6) == V{79, 76, 72, 67, 64, 60}));
    auto r = play(Mode::Random, Insert::Off, 2, 64);
    CHECK(r.size() == 64);
    bool inPool = true; int distinct = 0; bool seen[128] {};
    for (int n : r) { inPool &= (n % 12 == 0 || n % 12 == 4 || n % 12 == 7) && n >= 60 && n <= 79; if (!seen[n]) { seen[n] = true; ++distinct; } }
    CHECK(inPool); CHECK(distinct >= 4);
}

static void testInserts() {
    CHECK((play(Mode::Up, Insert::Low, 1, 4) == V{60, 64, 60, 67}));
    CHECK((play(Mode::Up, Insert::High, 1, 4) == V{60, 67, 64, 67}));
    CHECK((play(Mode::Up, Insert::ThreeOne, 2, 9) == V{60, 64, 67, 64, 67, 72, 67, 72, 76}));
    CHECK((play(Mode::Up, Insert::FourTwo, 2, 8) == V{60, 64, 67, 72, 67, 72, 76, 79}));
    // the runs stop at the top instead of wrapping round, then start again
    CHECK((play(Mode::Up, Insert::ThreeOne, 1, 6) == V{60, 64, 67, 60, 64, 67}));
    CHECK((play(Mode::Up, Insert::ThreeOne, 2, 14) == V{60, 64, 67, 64, 67, 72, 67, 72, 76, 72, 76, 79, 60, 64}));
    CHECK((play(Mode::Up, Insert::FourTwo, 2, 10) == V{60, 64, 67, 72, 67, 72, 76, 79, 60, 64}));
    auto r = play(Mode::Random, Insert::Low, 1, 20);
    for (size_t i = 0; i < r.size(); i += 2) CHECK(r[i] == 60);
    for (size_t i = 1; i < r.size(); i += 2) CHECK(r[i] != 60);
}

static void testTimingAndGate() {
    Rig r; r.s.gate = 0.5f; r.chord(); r.run(3000, 97);
    CHECK((r.onTimes() == std::vector<long>{0, 1000, 2000}));
    CHECK(r.log.size() == 6 && r.log[1].at == 500 && !r.log[1].on);

    Rig t; t.s.gate = 1.f; t.chord(); t.run(2500);
    // tie: next note-on comes before the previous note-off, at the same sample
    CHECK(t.log.size() == 5 && t.log[1].on && t.log[1].at == 1000 && !t.log[2].on && t.log[2].at == 1000 && t.log[2].note == 60);

    Rig one; one.s.gate = 1.f; one.key(60); one.run(2500);
    CHECK(one.log.size() == 5 && !one.log[1].on && one.log[2].on);   // same pitch: off then on

    Rig sh; sh.s.shuffle = 1.f; sh.chord(); sh.run(4000);
    auto times = sh.onTimes();
    CHECK(times.size() == 4 && std::labs(times[1] - 1333) <= 1 && times[2] == 2000 && std::labs(times[3] - 3333) <= 1);

    Rig off; off.chord(); off.run(1200);
    off.up(60, 10); off.up(64, 10); off.up(67, 10); off.run(3000);
    CHECK(off.soundingCount() == 0);
    CHECK(off.notes().size() == 2);
    CHECK(off.log.back().at == 1210);

    Rig w; w.window = 300; w.key(60, 90, 0); w.key(48, 90, 100); w.run(2000);
    CHECK(w.notes()[0] == 48 && w.onTimes()[0] == 300 && w.onTimes()[1] == 1000);
}

static void testPattern() {
    Rig r; r.s.patternLength = 4; r.s.steps[1] = StepMute; r.chord(); r.run(8000);
    CHECK((r.notes() == V{60, 64, 67, 60, 64, 67}));              // the note waits through a rest
    CHECK((r.onTimes() == std::vector<long>{0, 2000, 3000, 4000, 6000, 7000}));
    Rig a; a.s.patternLength = 4; a.s.steps[1] = StepMute; a.s.restsAdvance = true; a.chord(); a.run(4000);
    CHECK((a.notes() == V{60, 67, 60}));                           // the rest uses up a note
    Rig all; all.s.steps.fill(StepMute); all.chord(); all.run(5000);
    CHECK(all.notes().empty());
}

static void testVelocity() {
    Rig r; r.key(60, 40); r.run(1000); CHECK(r.log[0].vel == 40);
    Rig f; f.s.fixedVelocity = true; f.s.velocity = 77; f.key(60, 40); f.run(1000); CHECK(f.log[0].vel == 77);
    Rig a; a.s.steps[0] = StepAccent; a.s.accent = 50; a.key(60, 100); a.run(1000); CHECK(a.log[0].vel == 127);
}

static void testSingleRepeat() {
    Rig r; r.key(60); r.run(4000); CHECK(r.notes().size() == 4);
    Rig n; n.s.repeatSingle = false; n.key(60); n.run(4000); CHECK(n.notes().size() == 1);
    n.up(60); n.run(100); n.key(62); n.run(3000); CHECK(n.notes().size() == 2);
    Rig o; o.s.repeatSingle = false; o.s.octaves = 2; o.key(60); o.run(4000); CHECK(o.notes().size() == 4);
}

static void testHold() {
    Rig r; r.s.hold = true; r.chord(); r.run(500); r.up(60); r.up(64); r.up(67); r.run(3500);
    CHECK(r.notes().size() == 4);
    r.key(62); r.key(65); r.run(4000);                             // new chord replaces the old one
    CHECK(r.e.numKeys() == 2);
    r.key(69); r.run(100); CHECK(r.e.numKeys() == 3);              // still held keys: add
    r.s.hold = false; r.up(62); r.up(65); r.up(69); r.run(2000);
    CHECK(r.e.numKeys() == 0 && r.soundingCount() == 0);

    Rig p; p.pedal(true); p.key(60); p.run(100); p.up(60); p.run(2000);
    CHECK(p.notes().size() == 3);
    p.pedal(false); p.run(2000); CHECK(p.notes().size() == 3 && p.soundingCount() == 0);
}

static void testOctaveShiftAndRange() {
    Rig r; r.s.octaveShift = -2; r.key(60); r.run(100); CHECK(r.notes()[0] == 36);
    Rig h; h.s.octaveShift = 3; h.s.octaves = 4; h.key(120); h.run(8000);
    for (int n : h.notes()) CHECK(n <= 127);
}

static void testHostSync() {
    Rig r; r.host = true; r.pos = 0.5; r.chord(); r.run(3000);
    CHECK((r.onTimes() == std::vector<long>{500, 1500, 2500}));     // lands on the host grid

    Rig g; g.host = true; g.pos = 2.05; g.chord(); g.run(1500);
    CHECK(g.onTimes()[0] == 0 && std::labs(g.onTimes()[1] - 950) <= 1); // slightly late still counts

    // A loop jump releases the note and carries on from the new position.
    Rig l; l.host = true; l.chord(); l.run(2200, 100);
    l.pos = 0.0; l.run(1000, 100);
    CHECK(l.notes().size() == 4 && l.onTimes()[3] == 2200);
    CHECK(l.soundingCount() >= 0 && l.soundingCount() <= 1);

    // Stopping the transport drops latched notes and leaves nothing sounding.
    Rig s; s.host = true; s.s.hold = true; s.key(60); s.run(100); s.up(60); s.run(900);
    s.out.clear(); s.e.dropLatched(s.s, 0, s.out);
    CHECK(s.e.numKeys() == 0 && s.e.sounding() == -1);
}

static void testBlockSizeIndependence() {
    auto render = [](int bs) {
        Rig r; r.host = true; r.s.gate = 0.7f; r.s.shuffle = 0.4f; r.s.octaves = 2; r.s.insert = Insert::Low;
        r.s.steps[3] = StepMute; r.inc = 1.0 / 5512.5; r.chord(); r.run(200000, bs);
        std::string out;
        for (auto& x : r.log) out += std::to_string(x.at / 4) + (x.on ? "+" : "-") + std::to_string(x.note) + " ";
        return std::make_pair((int) r.log.size(), r.notes());
    };
    const auto a = render(32), b = render(1024), c = render(1);
    CHECK(a.first == b.first && a.second == b.second);
    CHECK(a.first == c.first && a.second == c.second);
}

static void testStress() {
    Rig r; uint32_t x = 12345;
    auto rnd = [&](int n) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return (int) (x % (uint32_t) n); };
    for (int i = 0; i < 20000; ++i) {
        if (rnd(3) == 0) r.key(rnd(128), 1 + rnd(127), rnd(64));
        if (rnd(3) == 0 && r.e.numKeys() > 0) r.up(r.e.keyNote(rnd(r.e.numKeys())), rnd(64));
        if (rnd(40) == 0) r.pedal(rnd(2) == 0);
        if (rnd(30) == 0) { r.s.mode = (Mode) rnd(5); r.s.insert = (Insert) rnd(5); r.s.octaves = 1 + rnd(4); r.s.hold = rnd(4) == 0;
                            r.s.gate = rnd(101) / 100.f; r.s.shuffle = rnd(101) / 100.f; r.s.octaveShift = rnd(7) - 3;
                            r.s.patternLength = 1 + rnd(16); r.s.steps[(size_t) rnd(16)] = (uint8_t) rnd(3); }
        if (rnd(200) == 0) { r.host = !r.host; r.pos = rnd(100); }
        r.inc = 0.0001 + rnd(1000) / 20000.0;
        r.block(64);
        const int s = r.soundingCount();
        CHECK(s == (r.e.sounding() >= 0 ? 1 : 0));                 // strictly monophonic, never stuck
        if (s != (r.e.sounding() >= 0 ? 1 : 0)) break;
    }
}

int main() {
    testModes(); testInserts(); testTimingAndGate(); testPattern(); testVelocity(); testSingleRepeat();
    testHold(); testOctaveShiftAndRange(); testHostSync(); testBlockSizeIndependence(); testStress();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
