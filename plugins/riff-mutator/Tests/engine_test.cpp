#include "Engine/MutatorEngine.h"
#include <cstdio>
#include <cstdlib>
#include <map>

using namespace rm;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static Pattern riff() {
    Pattern p;
    const int pitches[8] = { 48, 51, 55, 60, 58, 55, 51, 53 };
    for (int i = 0; i < 8; ++i) { Note n; n.start = i * 480; n.length = 200; n.pitch = pitches[i]; n.velocity = 90; p.notes.add(n); }
    return p;
}
static bool same(const NoteList& a, const NoteList& b) {
    if (a.n != b.n) return false;
    for (int i = 0; i < a.n; ++i) {
        const auto& x = a.note[(size_t) i]; const auto& y = b.note[(size_t) i];
        if (x.start != y.start || x.pitch != y.pitch || x.length != y.length || x.velocity != y.velocity) return false;
    }
    return true;
}
static Amounts all(double v) {
    Amounts a; a.rhythm = a.pitch = a.octave = a.order = a.length = a.accent = v; return a;
}

static void mutationTests() {
    const auto p = riff();
    NoteList x, y;
    mutate(p, all(0), 5, x);
    CHECK(same(x, p.notes));
    auto half = all(0.5);
    mutate(p, half, 5, x); mutate(p, half, 5, y);
    CHECK(same(x, y));
    CHECK(!same(x, p.notes));
    mutate(p, half, 6, y);
    CHECK(!same(x, y));
    auto none = all(0.8); none.stray = 0;
    mutate(p, none, 5, x);
    CHECK(same(x, p.notes));
    Pattern plain = p; plain.mutate = false;
    mutate(plain, all(1), 5, x);
    CHECK(same(x, p.notes));

    // scale lock, ranges and no same-pitch overlaps, over many seeds
    for (uint32_t seed = 1; seed < 400; ++seed) {
        auto a = all(1.0); a.density = (seed % 3) - 1.0; a.scale = 2; a.root = 0; a.stray = 2.0; a.anchor = (int) (seed % 3);
        mutate(p, a, seed, x);
        for (int i = 0; i < x.n; ++i) {
            const auto& n = x.note[(size_t) i];
            CHECK(inScale(n.pitch, 0, 2));
            CHECK(n.start >= 0 && n.start < loopTicks(p) && n.length >= 1 && n.velocity >= 1 && n.velocity <= 127);
            for (int j = i + 1; j < x.n; ++j)
                if (x.note[(size_t) j].pitch == n.pitch) CHECK(n.start + n.length <= x.note[(size_t) j].start);
        }
        if (a.anchor == AnchorFirst) CHECK(x.n > 0 && x.note[0].start == 0 && x.note[0].pitch == 48);
    }
    // density
    Amounts d; d.density = -1; mutate(p, d, 3, x); CHECK(x.n < p.notes.n && x.n >= 1);
    d.density = 1; mutate(p, d, 3, x); CHECK(x.n > p.notes.n);
    // order only swaps: same onsets, same set of pitches
    Amounts o; o.order = 1; mutate(p, o, 9, x);
    CHECK(x.n == p.notes.n && !same(x, p.notes));
    std::map<int, int> count;
    for (int i = 0; i < x.n; ++i) { CHECK(x.note[(size_t) i].start == p.notes.note[(size_t) i].start); ++count[x.note[(size_t) i].pitch]; --count[p.notes.note[(size_t) i].pitch]; }
    for (auto& c : count) CHECK(c.second == 0);
    // a full pattern at maximum density must not overflow
    Pattern full; full.steps = kMaxSteps;
    for (int i = 0; i < kMaxNotes; ++i) { Note n; n.start = (i / 2) * 240; n.pitch = 40 + (i % 2) * 7; full.notes.add(n); }
    auto a = all(1); a.density = 1;
    mutate(full, a, 1, x);
    CHECK(x.n <= kMaxNotes);
}

static void playerTests(int block) {
    const auto p = riff();
    Player pl; EventList ev; PlaySettings s; s.seed = 4; s.evolve = 1; s.cc1 = 20; s.accentChannel = 3;
    auto a = all(0.7); a.density = 0.5;
    const double bps = 120.0 / 60.0 / 48000.0;
    std::map<int, int> on;
    int notes = 0;
    double beat = 0;
    for (int i = 0; beat < 16.0; ++i, beat += block * bps) {
        ev.clear();
        pl.process(p, a, s, beat, bps, block, ev);
        for (int k = 0; k < ev.n; ++k) {
            const auto& e = ev.e[(size_t) k];
            CHECK(e.offset >= 0 && e.offset < block);
            const int key = e.channel * 1000 + e.data1;
            if (e.type == Event::NoteOn) { CHECK(on[key] == 0); on[key] = 1; ++notes; }
            else if (e.type == Event::NoteOff) { CHECK(on[key] == 1); on[key] = 0; }
        }
    }
    ev.clear(); pl.stop(ev, 0);
    for (int k = 0; k < ev.n; ++k) on[ev.e[(size_t) k].channel * 1000 + ev.e[(size_t) k].data1] = 0;
    for (auto& o : on) CHECK(o.second == 0);
    CHECK(notes > 40);
}

static void timingTests() {
    Pattern p = riff(); p.mutate = false; p.shuffle = 75;
    Note n; n.start = 240; n.length = 60; n.pitch = 72; p.notes.add(n);
    Player pl; EventList ev; PlaySettings s;
    pl.process(p, Amounts(), s, 0.0, 0.001, 1000, ev);         // one quarter note
    bool found = false;
    for (int i = 0; i < ev.n; ++i)
        if (ev.e[(size_t) i].type == Event::NoteOn && ev.e[(size_t) i].data1 == 72) { found = true; CHECK(std::abs(ev.e[(size_t) i].offset - 375) <= 1); }
    CHECK(found);
}

static void recordTests() {
    Pattern p; p.steps = 4;
    Recorder r;
    r.stepOn(p, 60, 100); r.stepOn(p, 64, 80); r.stepOff(p, 60); r.stepOff(p, 64);
    CHECK(p.notes.n == 2 && r.cursor() == 1);
    r.tie(p);
    CHECK(p.notes.note[0].length > 240 && r.cursor() == 2);
    r.rest(p); r.stepOn(p, 67, 90); r.stepOff(p, 67);
    r.rest(p);
    CHECK(p.steps == 5 && p.notes.n == 3);
    r.deleteLast(p); r.deleteLast(p);
    CHECK(p.notes.n == 2 && r.cursor() == 3);

    Pattern l; Recorder rl;
    rl.liveOn(l, 250, 60, 99, true);
    rl.liveOff(l, 1000, 60);
    CHECK(l.notes.n == 1 && l.notes.note[0].start == 240 && l.notes.note[0].length == 760);
}

static void fileTests() {
    Bank b; b.slot[2] = riff(); b.slot[2].shuffle = 60; b.slot[2].mutate = false;
    Bank c;
    CHECK(readBank(writeBank(b), c));
    CHECK(same(b.slot[2].notes, c.slot[2].notes) && c.slot[2].shuffle == 60 && !c.slot[2].mutate);
    CHECK(!readBank("nonsense", c));

    Pattern p = riff();
    setRate(p, 5);
    CHECK(p.notes.note[1].start == 960 && loopTicks(p) == 7680);
    rotate(p, -1);
    CHECK(p.notes.n == 8 && p.notes.note[7].start == 7200);
    int root = -1, scale = -1;
    detectKey(riff().notes, root, scale);
    CHECK(root == 0);
}

int main() {
    mutationTests();
    for (int block : { 32, 441, 2048 }) playerTests(block);
    timingTests();
    recordTests();
    fileTests();
    if (failures == 0) std::printf("All engine tests passed\n");
    return failures == 0 ? EXIT_SUCCESS : EXIT_FAILURE;
}
