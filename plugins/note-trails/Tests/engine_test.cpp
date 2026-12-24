// Engine tests (no JUCE).
#include "Engine/EchoEngine.h"
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

using namespace trails;

static int failures = 0, checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

struct Ev { long at; bool on; int note, vel; };

struct Rig {
    std::unique_ptr<Engine> e = std::make_unique<Engine>();
    std::unique_ptr<EventList> out = std::make_unique<EventList>();
    Settings s;
    double delay = 1000;
    long time = 0;
    std::vector<Ev> log;
    std::vector<InEvent> pending;

    void key(int note, int vel = 100, int offset = 0) { pending.push_back({ InEvent::NoteOn, offset, note, vel }); }
    void up(int note, int offset = 0) { pending.push_back({ InEvent::NoteOff, offset, note, 0 }); }
    void block(int n) {
        out->clear();
        e->process(s, delay, n, pending.data(), (int) pending.size(), *out);
        pending.clear();
        collect(n);
        time += n;
    }
    void collect(int n) {
        for (int i = 0; i < out->n; ++i) {
            const auto& o = out->e[(size_t) i];
            CHECK(o.offset >= 0 && o.offset < n);
            log.push_back({ time + o.offset, o.on, o.note, o.velocity });
        }
    }
    void run(long samples, int blockSize = 128) {
        while (samples > 0) { const int n = (int) std::min<long>(samples, blockSize); block(n); samples -= n; }
    }
    std::vector<Ev> ons() const { std::vector<Ev> v; for (auto& x : log) if (x.on) v.push_back(x); return v; }
    std::vector<int> notes() const { std::vector<int> v; for (auto& x : ons()) v.push_back(x.note); return v; }
    std::vector<int> vels() const { std::vector<int> v; for (auto& x : ons()) v.push_back(x.vel); return v; }
    std::vector<long> times() const { std::vector<long> v; for (auto& x : ons()) v.push_back(x.at); return v; }
    std::vector<long> offTimes() const { std::vector<long> v; for (auto& x : log) if (!x.on) v.push_back(x.at); return v; }
    bool balanced() const {
        int n[128] = {};
        for (auto& x : log) { n[x.note] += x.on ? 1 : -1; if (n[x.note] < 0 || n[x.note] > 1) return false; }
        for (int v : n) if (v != 0) return false;
        return true;
    }
};
using V = std::vector<int>;
using L = std::vector<long>;

static void testTiming() {
    Rig r; r.s.repeats = 3; r.s.velocityPercent = 100;
    r.key(60); r.block(100); r.up(60, 50); r.block(100); r.run(5000);
    CHECK((r.times() == L{0, 1000, 2000, 3000}));
    CHECK((r.offTimes() == L{150, 1150, 2150, 3150}));     // repeats last as long as the key was held
    CHECK(r.balanced());
    CHECK(r.e->pending() == 0);
}

static void testVelocity() {
    Rig r; r.s.repeats = 3; r.s.velocityPercent = 50;
    r.key(60, 100); r.block(10); r.up(60); r.run(5000);
    CHECK((r.vels() == V{100, 50, 25, 13}));
    Rig l; l.s.repeats = 4; l.s.velocityPercent = 75; l.s.curve = Curve::Even;
    l.key(60, 100); l.block(10); l.up(60); l.run(6000);
    CHECK((l.vels() == V{100, 75, 50, 25}));               // the fourth fades to nothing
    Rig u; u.s.repeats = 3; u.s.velocityPercent = 150;
    u.key(60, 80); u.block(10); u.up(60); u.run(5000);
    CHECK((u.vels() == V{80, 120, 127, 127}));
    CHECK(r.balanced() && l.balanced() && u.balanced());
}

static void testPitchAndScale() {
    Rig r; r.s.repeats = 3; r.s.pitch = 7;
    r.key(60); r.block(10); r.up(60); r.run(5000);
    CHECK((r.notes() == V{60, 67, 74, 81}));
    Rig c; c.s.repeats = 4; c.s.pitch = 1; c.s.scale = 1;  // C major, ties go up
    c.key(60); c.block(10); c.up(60); c.run(6000);
    CHECK((c.notes() == V{60, 62, 62, 64, 64}));
    CHECK(c.balanced());
    CHECK(snapToScale(61, 1, 0, -1) == 60);
    CHECK(snapToScale(61, 1, 0, 1) == 62);
    CHECK(snapToScale(66, 1, 2, 1) == 66);                 // F# is in D major
    CHECK(snapToScale(61, 0, 0, 1) == 61);
    Rig high; high.s.repeats = 4; high.s.pitch = 12;
    high.key(110); high.block(10); high.up(110); high.run(6000);
    CHECK((high.notes() == V{110, 122}));                  // out of range repeats are silent
    CHECK(high.balanced());
}

static void testMutes() {
    Rig r; r.s.repeats = 4; r.s.velocityPercent = 100;
    r.s.play[0] = false; r.s.play[2] = false;
    r.key(60); r.block(10); r.up(60); r.run(6000);
    CHECK((r.times() == L{1000, 3000, 4000}));
    CHECK(r.balanced());
    Rig none; none.s.repeats = 0;
    none.key(60); none.block(10); none.up(60); none.run(3000);
    CHECK((none.notes() == V{60}));
}

static void testFixedLength() {
    Rig r; r.s.repeats = 2; r.s.fixedLength = true; r.s.gate = 0.25;
    r.key(60); r.run(600); r.up(60); r.run(4000);
    CHECK((r.offTimes() == L{600, 1250, 2250}));
    CHECK(r.balanced());
}

static void testOverlap() {
    Rig r; r.s.repeats = 2; r.s.velocityPercent = 100;
    r.key(60); r.run(2500); r.up(60); r.run(5000);          // held across its own repeats
    CHECK((r.times() == L{0, 1000, 2000}));
    CHECK(r.balanced());
    CHECK(r.log.back().at == 4500);                         // released with the last repeat
    Rig again; again.s.repeats = 3;
    again.key(60); again.run(100); again.up(60); again.run(100); again.key(60); again.run(100); again.up(60); again.run(9000);
    CHECK(again.ons().size() == 8);
    CHECK(again.balanced());
}

static void testStacked() {
    Rig r; r.delay = 0; r.s.repeats = 2; r.s.pitch = 4;
    r.key(60); r.block(64); r.up(60); r.run(640);
    CHECK((r.notes() == V{60, 64, 68}));
    CHECK((r.times() == L{0, 0, 0}));
    CHECK(r.balanced());
    Rig u; u.delay = 0; u.s.repeats = 4; u.key(60); u.block(64); u.up(60); u.run(640);
    CHECK(u.ons().size() == 1);                             // same pitch, same moment: one note
    CHECK(u.balanced());
}

static void testSameSample() {
    Rig r; r.s.repeats = 2; r.s.pitch = 1;
    r.key(60); r.up(60); r.block(64); r.run(4000);
    CHECK(r.ons().size() == 3);
    CHECK((r.offTimes() == L{1, 1001, 2001}));
    CHECK(r.balanced());
}

static void testRelease() {
    Rig r; r.s.repeats = 8; r.key(60); r.key(64); r.run(1500);
    r.out->clear(); r.e->releaseAll(0, *r.out); r.collect(128); r.run(20000);
    CHECK(r.balanced());
    CHECK(r.e->pending() == 0);
}

static void testFlood() {
    // far more notes than the queue holds: nothing may hang
    Rig r; r.s.repeats = 16; r.s.pitch = 1; r.delay = 50000;
    for (int pass = 0; pass < 12; ++pass) {
        for (int n = 0; n < 128; ++n) r.key(n);
        r.block(64);
        for (int n = 0; n < 128; ++n) r.up(n);
        r.block(64);
    }
    r.run(1000000, 4096);
    CHECK(r.e->pending() == 0);
    CHECK(r.balanced());
}

static void testRandomPlaying() {
    std::srand(7);
    for (int trial = 0; trial < 200; ++trial) {
        Rig r;
        r.delay = std::rand() % 4 == 0 ? 0 : std::rand() % 700;
        r.s.repeats = std::rand() % 17;
        r.s.pitch = std::rand() % 25 - 12;
        r.s.scale = std::rand() % kNumScales;
        r.s.velocityPercent = 10 + std::rand() % 191;
        r.s.fixedLength = std::rand() % 2 == 0;
        for (auto& p : r.s.play) p = std::rand() % 4 != 0;
        bool down[128] = {};
        for (int i = 0; i < 60; ++i) {
            const int n = 50 + std::rand() % 8;
            if (down[n]) r.up(n); else r.key(n, 1 + std::rand() % 127);
            down[n] = !down[n];
            r.run(1 + std::rand() % 500);
        }
        for (int n = 0; n < 128; ++n) if (down[n]) r.up(n);
        r.run(30000);
        CHECK(r.e->pending() == 0);
        CHECK(r.balanced());
    }
}

int main() {
    testTiming(); testVelocity(); testPitchAndScale(); testMutes(); testFixedLength();
    testOverlap(); testStacked(); testSameSample(); testRelease(); testFlood(); testRandomPlaying();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
