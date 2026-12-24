// Engine tests (no JUCE).
#include "Engine/TwinEngine.h"
#include <algorithm>
#include <cstdio>
#include <vector>

using namespace twin;

static int failures = 0, checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

struct Ev { long at; bool on; int note, vel, channel, source; };
using V = std::vector<int>;
using L = std::vector<long>;

// 1/16 steps last 1000 samples. Arp B is off unless a test turns it on.
struct Rig {
    Engine e; Settings s; EventList out;
    double inc = 0.00025;
    bool host = false; double beat = 0.0, window = 0.0;
    long time = 0;
    std::vector<Ev> log;
    std::vector<InEvent> pending;

    Rig() { s.arp[1].on = false; s.arp[0].gate = 0.5f; s.arp[1].gate = 0.5f; }
    ArpSettings& a() { return s.arp[0]; }
    ArpSettings& b() { return s.arp[1]; }
    void key(int note, int vel = 90, int offset = 0) { pending.push_back({ InEvent::NoteOn, offset, note, vel, 1 }); }
    void up(int note) { pending.push_back({ InEvent::NoteOff, 0, note, 0, 1 }); }
    void pedal(bool d) { pending.push_back({ InEvent::Sustain, 0, d ? 1 : 0, 0, 1 }); }
    void chord() { key(64); key(60); key(67); }
    void block(int n) {
        out.clear();
        e.process(s, { host, beat, inc, window }, n, pending.data(), (int) pending.size(), out);
        pending.clear();
        for (int i = 0; i < out.n; ++i) {
            const auto& o = out.e[(size_t) i];
            CHECK(o.offset >= 0 && o.offset < n);
            log.push_back({ time + o.offset, o.on, o.note, o.velocity, o.channel, o.source });
        }
        time += n; beat += n * inc;
    }
    void run(long samples, int blockSize = 128) {
        while (samples > 0) { const int n = (int) std::min<long>(samples, blockSize); block(n); samples -= n; }
    }
    V notes(int source = -1) const { V v; for (auto& x : log) if (x.on && (source < 0 || x.source == source)) v.push_back(x.note); return v; }
    L onTimes() const { L v; for (auto& x : log) if (x.on) v.push_back(x.at); return v; }
    L offTimes() const { L v; for (auto& x : log) if (!x.on) v.push_back(x.at); return v; }
    // Every note-off matches a note that is on, and returns what is still on.
    int balance() const {
        int on[17][128] {}; int total = 0;
        for (auto& x : log) {
            if (x.on) { ++on[x.channel][x.note]; ++total; }
            else { CHECK(on[x.channel][x.note] > 0); --on[x.channel][x.note]; --total; }
        }
        return total;
    }
};

static V play(Direction d, int octaves, int count, bool repeat = false) {
    Rig r; r.a().direction = d; r.a().octaves = octaves; r.a().repeat = repeat; r.chord(); r.run(count * 1000);
    return r.notes();
}

static void testDirections() {
    CHECK((play(Direction::Up, 1, 4) == V{60, 64, 67, 60}));
    CHECK((play(Direction::Down, 1, 4) == V{67, 64, 60, 67}));
    CHECK((play(Direction::UpDown, 1, 6) == V{60, 64, 67, 64, 60, 64}));
    CHECK((play(Direction::Played, 1, 4) == V{64, 60, 67, 64}));
    CHECK((play(Direction::Up, 2, 6) == V{60, 64, 67, 72, 76, 79}));
    CHECK((play(Direction::Up, 1, 6, true) == V{60, 60, 64, 64, 67, 67}));
    const auto r = play(Direction::Random, 2, 64);
    CHECK(r.size() == 64);
    for (int n : r) CHECK((n % 12 == 0 || n % 12 == 4 || n % 12 == 7) && n >= 60 && n <= 79);
    const auto rr = play(Direction::Random, 2, 32, true);
    for (size_t i = 0; i + 1 < rr.size(); i += 2) CHECK(rr[i] == rr[i + 1]);
}

static void testTimingGateAndTranspose() {
    Rig r; r.chord(); r.run(3000, 97);
    CHECK((r.onTimes() == L{0, 1000, 2000}));
    CHECK((r.offTimes() == L{500, 1500, 2500}));

    Rig longGate; longGate.a().gate = 3.f; longGate.chord(); longGate.run(4000);
    CHECK((longGate.offTimes() == L{3000}));                 // notes overlap
    CHECK(longGate.e.soundingCount(0) == 3);
    longGate.up(60); longGate.up(64); longGate.up(67); longGate.run(100);
    CHECK(longGate.balance() == 0);

    Rig lone; lone.a().gate = 4.f; lone.key(60); lone.run(3200);     // same pitch every step: retriggered cleanly
    CHECK(lone.notes().size() == 4);
    CHECK(lone.balance() == 1);

    Rig t; t.a().transpose = 7; t.chord(); t.run(3000);
    CHECK((t.notes() == V{67, 71, 74}));

    Rig sw; sw.a().shuffle = 0.6f; sw.chord(); sw.run(4000);
    CHECK((sw.onTimes() == L{0, 1200, 2000, 3200}));

    Rig rate; rate.a().stepBeats = 0.5; rate.chord(); rate.run(6000);
    CHECK((rate.onTimes() == L{0, 2000, 4000}));
}

static void testStepsShiftVelocity() {
    Rig r; r.a().stepsOn = true; r.a().steps = 2; r.chord(); r.run(5000);
    CHECK((r.notes() == V{60, 64, 60, 64, 60}));
    Rig longer; longer.a().stepsOn = true; longer.a().steps = 4; longer.chord(); longer.run(6000);
    CHECK((longer.notes() == V{60, 64, 67, 60, 60, 64}));
    Rig sh; sh.a().shift = 1; sh.chord(); sh.run(3000);
    CHECK((sh.notes() == V{64, 67, 60}));
    Rig neg; neg.a().shift = -1; neg.chord(); neg.run(3000);
    CHECK((neg.notes() == V{67, 60, 64}));
    Rig vel; vel.a().velocityOn = true; vel.a().stepsOn = true; vel.a().steps = 3;
    vel.a().velocity[0] = 120; vel.a().velocity[1] = 0; vel.a().velocity[2] = 40;
    vel.chord(); vel.run(3000);
    CHECK((vel.notes() == V{60, 67}));
    CHECK(vel.log[0].vel == 120 && vel.log[2].vel == 40);
    Rig asPlayed; asPlayed.key(60, 33); asPlayed.run(1000);
    CHECK(asPlayed.log[0].vel == 33);
}

static int cells(int r1, int r2 = 0, int r3 = 0, int r4 = 0) { return r1 | (r2 << 2) | (r3 << 4) | (r4 << 6); }

static void testPattern() {
    Rig r; auto& a = r.a(); a.patternOn = true; a.steps = 4; a.gate = 1.f;
    a.pattern[0] = (uint8_t) cells(2, 0, 2); a.pattern[1] = (uint8_t) cells(0, 1);
    a.pattern[3] = (uint8_t) cells(0, 0, 0, 3);         // row 4: only three keys, so silent
    r.chord(); r.run(8000);
    CHECK((r.notes() == V{60, 67, 64, 60, 67, 64}));
    CHECK((r.onTimes() == L{0, 0, 1000, 4000, 4000, 5000}));
    CHECK(r.offTimes()[0] >= 666 && r.offTimes()[0] <= 668);
    CHECK(r.balance() == 0);

    Rig tie; auto& t = tie.a(); t.patternOn = true; t.steps = 4; t.gate = 1.f;
    t.pattern[0] = 3; t.pattern[1] = 3; t.pattern[2] = 1;       // one note for two and a third steps
    tie.key(60); tie.run(4000);
    CHECK((tie.onTimes() == L{0}));
    CHECK(tie.offTimes().size() == 1 && tie.offTimes()[0] >= 2332 && tie.offTimes()[0] <= 2336);

    Rig end; auto& en = end.a(); en.patternOn = true; en.steps = 2; en.gate = 1.f; en.pattern[0] = 3;
    end.key(60); end.run(2000);
    CHECK(end.offTimes().size() == 1 && end.offTimes()[0] >= 1000 && end.offTimes()[0] <= 1003);

    Rig oct; auto& o = oct.a(); o.patternOn = true; o.steps = 1; o.octaves = 3; o.pattern[0] = 2;
    oct.key(60); oct.run(4000);
    CHECK((oct.notes() == V{60, 72, 84, 60}));

    Rig down; auto& d = down.a(); d.patternOn = true; d.steps = 3; d.direction = Direction::Down;
    d.pattern[0] = (uint8_t) cells(2); d.pattern[1] = (uint8_t) cells(0, 2); d.pattern[2] = (uint8_t) cells(0, 0, 2);
    down.chord(); down.run(3000);
    CHECK((down.notes() == V{67, 64, 60}));
}

static void testSplitAndThrough() {
    Rig r; r.a().low = 0; r.a().high = 59; r.b().on = true; r.b().low = 60; r.b().high = 96; r.b().stepBeats = 0.5; r.b().channel = 2;
    r.key(40); r.key(72); r.key(100, 77); r.run(4000);
    CHECK((r.notes(0) == V{40, 40, 40, 40}));
    CHECK((r.notes(1) == V{72, 72}));
    CHECK((r.notes(kThru) == V{100}));                     // outside both ranges: passed straight through
    for (auto& x : r.log) CHECK(x.channel == (x.source == 1 ? 2 : 1));
    r.up(100); r.up(40); r.up(72); r.run(1000);
    CHECK(r.balance() == 0);

    Rig layer; layer.b().on = true; layer.b().transpose = 12; layer.key(60); layer.run(1000);
    CHECK((layer.notes() == V{60, 72}));
    // both arpeggiators on the same note: retriggered, and released only when both let go
    Rig same; same.b().on = true; same.b().gate = 0.9f; same.key(60); same.run(1000);
    CHECK(same.notes().size() == 2);
    CHECK(same.log.back().at >= 899 && same.log.back().at <= 901);
    CHECK(same.balance() == 0);

    Rig off; off.a().on = false; off.chord(); off.run(2000);
    CHECK((off.notes() == V{64, 60, 67}));
    off.up(64); off.up(60); off.up(67); off.run(100);
    CHECK(off.balance() == 0);

    Rig toggled; toggled.a().gate = 4.f; toggled.chord(); toggled.run(2500);
    toggled.a().on = false; toggled.run(500);
    CHECK(toggled.balance() == 0);
}

static void testHoldAndSustain() {
    Rig r; r.a().hold = true; r.chord(); r.run(1000);
    r.up(60); r.up(64); r.up(67); r.run(2000);
    CHECK((r.notes() == V{60, 64, 67}));
    r.key(50); r.run(2000);                                  // a new chord replaces the held one
    CHECK(r.notes().back() == 50 && r.e.numKeys(0) == 1);
    r.up(50); r.run(100); r.a().hold = false; r.run(2000);
    CHECK(r.e.numKeys(0) == 0 && r.balance() == 0);

    Rig p; p.pedal(true); p.chord(); p.run(500); p.up(60); p.up(64); p.up(67); p.run(2000);
    CHECK(p.notes().size() == 3);
    p.pedal(false); p.run(1000);
    CHECK(p.notes().size() == 3 && p.balance() == 0);
}

static void testHostSync() {
    Rig r; r.host = true; r.beat = 0.125; r.chord(); r.run(2000);
    CHECK((r.onTimes() == L{500, 1500}));                    // locked to the song's sixteenths
    r.beat = 8.0; r.run(1000);                               // locate
    CHECK(r.onTimes().back() == 2000);
    CHECK(r.balance() == 0 || r.balance() == 1);

    Rig slow; slow.host = true; slow.beat = 2.0; slow.a().stepBeats = 16.0; slow.chord(); slow.run(1000);
    CHECK((slow.onTimes() == L{0}));                         // a four-bar rate does not wait for the next four bars

    Rig mid; mid.host = true; mid.beat = 2.5; mid.a().stepBeats = 16.0; mid.chord(); mid.run(1000);
    CHECK((mid.onTimes() == L{0}));
    mid.beat = 21.5; mid.run(1000);                          // locating mid-bar restarts at once
    CHECK(mid.onTimes().size() == 2);

    Rig window; window.window = 300; window.key(67); window.run(100); window.key(60); window.run(900);
    CHECK((window.notes() == V{60}));
}

static void testStress() {
    Engine e; e.seed(1234);
    Settings s; EventList out; unsigned r = 99; int on[17][128] {};
    auto rnd = [&](int n) { r = r * 1103515245u + 12345u; return (int) ((r >> 16) % (unsigned) n); };
    bool ok = true;
    double beat = 0.0;
    for (int it = 0; it < 20000; ++it) {
        if (rnd(40) == 0)
            for (auto& a : s.arp) {
                a.on = rnd(8) != 0; a.low = rnd(64); a.high = a.low + rnd(64); a.stepBeats = 0.0625 * (1 + rnd(12));
                a.direction = (Direction) rnd(5); a.octaves = 1 + rnd(4); a.repeat = rnd(2) != 0; a.hold = rnd(4) == 0;
                a.stepsOn = rnd(2) != 0; a.steps = 1 + rnd(16); a.patternOn = rnd(2) != 0; a.velocityOn = rnd(2) != 0;
                a.shift = rnd(33) - 16; a.transpose = rnd(49) - 24; a.gate = 0.25f * (float) (1 + rnd(16));
                a.shuffle = (float) rnd(100) / 100.f; a.channel = 1 + rnd(2);
                for (auto& p : a.pattern) p = (uint8_t) rnd(256);
                for (auto& v : a.velocity) v = (uint8_t) rnd(128);
            }
        std::array<InEvent, 4> in {}; const int n = 1 + rnd(512); const int ni = rnd(10) == 0 ? 1 + rnd(3) : 0;
        for (int i = 0; i < ni; ++i) {
            const int t = rnd(20);
            in[(size_t) i] = { t < 9 ? InEvent::NoteOn : t < 18 ? InEvent::NoteOff : t == 18 ? InEvent::Sustain : InEvent::AllOff,
                               i * (n / 4), t == 18 ? rnd(2) : 40 + rnd(24), 1 + rnd(127), 1 };
        }
        const bool host = (it / 3000) % 2 == 1;
        out.clear();
        e.process(s, { host, beat, 0.0005, 100.0 }, n, in.data(), ni, out);
        beat += n * 0.0005;
        int last = 0;
        for (int i = 0; i < out.n; ++i) {
            const auto& o = out.e[(size_t) i];
            ok = ok && o.offset >= last && o.offset < n && o.note < 128; last = o.offset;
            int& c = on[o.channel][o.note];
            if (o.on) { ok = ok && c == 0; ++c; } else { ok = ok && c == 1; --c; }
        }
    }
    CHECK(ok);
    out.clear(); e.silence(0, out);
    for (int i = 0; i < out.n; ++i) --on[out.e[(size_t) i].channel][out.e[(size_t) i].note];
    int left = 0; for (auto& c : on) for (int v : c) left += v;
    CHECK(left == 0);
}

int main() {
    testDirections();
    testTimingGateAndTranspose();
    testStepsShiftVelocity();
    testPattern();
    testSplitAndThrough();
    testHoldAndSustain();
    testHostSync();
    testStress();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
