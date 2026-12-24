// Engine tests (no JUCE).
#include "Engine/WeaveEngine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace weave;

static int failures = 0, checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { if (++failures < 40) std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

struct Ev { long at; bool on; int note, vel, part; };

struct Rig {
    Engine e; Settings s; std::unique_ptr<EventList> out = std::make_unique<EventList>();
    double inc = 0.001;          // 1000 samples per step
    bool host = false; double pos = 0.0, window = 0.0;
    long time = 0;
    std::vector<Ev> log;
    std::vector<InEvent> pending;

    void key(int note, int vel = 90, int offset = 0) { pending.push_back({ InEvent::NoteOn, offset, note, vel }); }
    void up(int note) { pending.push_back({ InEvent::NoteOff, 0, note, 0 }); }
    void pedal(bool d) { pending.push_back({ InEvent::Sustain, 0, d ? 1 : 0, 0 }); }
    void block(int n) {
        Clock c { host, pos, inc, window };
        out->clear();
        e.process(s, c, n, pending.data(), (int) pending.size(), *out);
        pending.clear();
        for (int i = 0; i < out->n; ++i) {
            const auto& o = out->e[(size_t) i];
            CHECK(o.offset >= 0 && o.offset < n);
            log.push_back({ time + o.offset, o.on, o.note, o.velocity, o.part });
        }
        time += n; pos += n * inc;
    }
    void run(long samples, int blockSize = 128) {
        while (samples > 0) { const int n = (int) std::min<long>(samples, blockSize); block(n); samples -= n; }
    }
    void chord() { key(64); key(60); key(67); key(71); }
    std::vector<Ev> ons(int part = -1) const { std::vector<Ev> v; for (auto& x : log) if (x.on && (part < 0 || x.part == part)) v.push_back(x); return v; }
    int balance() const { int n = 0; for (auto& x : log) n += x.on ? 1 : -1; return n; }
    // every note-on has its note-off and no pitch is started twice without one
    bool wellFormed() const {
        int open[128] = {};
        for (auto& x : log) { open[x.note] += x.on ? 1 : -1; if (open[x.note] < 0 || open[x.note] > 1) return false; }
        return true;
    }
};

static Chord cmaj7() { Chord c; for (int n : { 60, 64, 67, 71 }) c.add(n, 90); return c; }

static std::vector<Hit> cycleOf(const Settings& s, const Chord& c, int64_t cycle = 0) {
    std::vector<Hit> v;
    for (int i = 0; i < s.steps; ++i) {
        Hit h[kMaxHits];
        const int n = planStep(s, c, i, cycle, h, kMaxHits);
        for (int k = 0; k < n; ++k) { h[k].at += (float) i; v.push_back(h[k]); }
    }
    return v;
}
static int countPart(const std::vector<Hit>& v, int part) { int n = 0; for (auto& h : v) n += h.part == part; return n; }

static void patternsAndShapes() {
    std::set<std::string> seen;
    for (int i = 0; i < kWarpPatterns; ++i) {
        const char* p = warpPattern(i);
        CHECK(std::strlen(p) == 16);
        CHECK(std::strspn(p, ".123abc") == 16);
        CHECK(seen.insert(p).second);
    }
    std::set<std::vector<int>> shapes;
    std::set<std::string> names;
    for (int sh = 0; sh < kShapes; ++sh) {
        for (int n = 1; n <= 40; ++n) {
            int out[kMaxShapeLen];
            const int len = buildShape(sh, n, out, kMaxShapeLen);
            CHECK(len > 0 && len <= kMaxShapeLen);
            for (int i = 0; i < len; ++i) CHECK(out[i] >= -n && out[i] < 2 * n);
        }
        int out[kMaxShapeLen];
        const int len = buildShape(sh, 5, out, kMaxShapeLen);
        CHECK(shapes.insert(std::vector<int>(out, out + len)).second);
        CHECK(names.insert(shapeName(sh)).second);
    }
}

static void layers() {
    Settings s;                       // pattern 1: the lowest note on the downbeat
    s.density = 0.f;
    auto v = cycleOf(s, cmaj7());
    CHECK(v.size() == 1 && v[0].note == 60 && v[0].at == 0.f && v[0].part == Warp);

    s.density = 1.f;                  // every open step gets a weft note
    v = cycleOf(s, cmaj7());
    CHECK(countPart(v, Weft) == 15);
    for (auto& h : v) if (h.part == Weft) CHECK(h.note != 60);   // never the warp's pitch at octave 0

    int last = 0;                     // density only ever adds notes
    std::set<float> before;
    for (int d = 0; d <= 20; ++d) {
        s.density = (float) d / 20.f;
        std::set<float> now;
        for (auto& h : cycleOf(s, cmaj7())) if (h.part == Weft) now.insert(h.at);
        CHECK((int) now.size() >= last);
        CHECK(std::includes(now.begin(), now.end(), before.begin(), before.end()));
        before = now; last = (int) now.size();
    }

    // shift moves the rhythm and keeps the order of the notes
    s.density = 0.3f;
    std::vector<int> a, b; std::vector<float> at, bt;
    for (auto& h : cycleOf(s, cmaj7())) if (h.part == Weft) { a.push_back(h.note); at.push_back(h.at); }
    s.shift = 1;
    for (auto& h : cycleOf(s, cmaj7())) if (h.part == Weft) { b.push_back(h.note); bt.push_back(h.at); }
    CHECK(a == b);
    for (size_t i = 0; i < at.size() && i < bt.size(); ++i) CHECK(bt[i] == at[i] + 1.f);
    s.shift = 0;

    // switching a layer off silences it but leaves the other one as it was
    s.warpPattern = 34; s.density = 0.5f;
    const auto both = cycleOf(s, cmaj7());
    s.warp.on = false;
    const auto weftOnly = cycleOf(s, cmaj7());
    CHECK(countPart(weftOnly, Warp) == 0 && countPart(weftOnly, Weft) == countPart(both, Weft));
    s.warp.on = true; s.weft.on = false;
    CHECK(countPart(cycleOf(s, cmaj7()), Weft) == 0);
    s.weft.on = true;

    // octaves and velocity
    s.warpPattern = 1; s.warp.octave = -1; s.weft.octave = 2; s.weft.fixedVelocity = true; s.weft.velocity = 33; s.warp.velocityOffset = 10;
    for (auto& h : cycleOf(s, cmaj7())) {
        if (h.part == Warp) CHECK(h.note == 48 && h.velocity == 100);
        else CHECK(h.note >= 88 && h.velocity == 33);
    }

    // shapes run on across passes
    Settings t; t.density = 1.f; t.shape = 37;
    std::vector<int> p0, p1;
    for (auto& h : cycleOf(t, cmaj7(), 0)) if (h.part == Weft) p0.push_back(h.note);
    for (auto& h : cycleOf(t, cmaj7(), 1)) if (h.part == Weft) p1.push_back(h.note);
    CHECK(p0 != p1);

    // any chord size, any pattern, any step count
    for (int n = 1; n <= kMaxKeys; n += 3) {
        Chord c; for (int i = 0; i < n; ++i) c.add(30 + i * 3, 80);
        for (int pat = 0; pat < kWarpPatterns; pat += 5) {
            Settings x; x.warpPattern = pat; x.shape = pat % kShapes; x.steps = 4 + pat % 61; x.density = 1.f;
            x.jumpAmount = 1.f; x.jump = Jump::Up2; x.ratchetAmount = 1.f; x.ratchet = Ratchet::Quad;
            for (auto& h : cycleOf(x, c)) CHECK(h.note < 128 && h.velocity >= 1);
        }
    }
}

static void modifiers() {
    Settings s; s.density = 1.f;
    const int plain = (int) cycleOf(s, cmaj7()).size();
    s.ratchetAmount = 1.f;
    s.ratchet = Ratchet::Mute;   CHECK(cycleOf(s, cmaj7()).empty());
    s.ratchet = Ratchet::Double; CHECK((int) cycleOf(s, cmaj7()).size() == 2 * plain);
    s.ratchet = Ratchet::Quad;   CHECK((int) cycleOf(s, cmaj7()).size() == 4 * plain);
    s.ratchetWeftOnly = true;    CHECK(countPart(cycleOf(s, cmaj7()), Warp) == 1);
    s.ratchetAmount = 0.5f; s.ratchet = Ratchet::Mute;
    const auto a = cycleOf(s, cmaj7()), b = cycleOf(s, cmaj7());
    CHECK(a.size() == b.size() && (int) a.size() > 1 && (int) a.size() < plain);
    int different = 0;
    for (uint32_t seed = 2; seed < 12; ++seed) {
        s.ratchetSeed = seed;
        const auto c = cycleOf(s, cmaj7());
        bool same = c.size() == a.size();
        for (size_t i = 0; same && i < c.size(); ++i) same = c[i].at == a[i].at;
        different += !same;
    }
    CHECK(different >= 8);

    Settings j; j.density = 1.f;
    const auto base = cycleOf(j, cmaj7());
    j.jumpAmount = 1.f; j.jump = Jump::Down1;
    const auto moved = cycleOf(j, cmaj7());
    CHECK(base.size() == moved.size());
    for (size_t i = 0; i < base.size(); ++i)
        CHECK(moved[i].note == base[i].note - (base[i].part == Weft ? 12 : 0));
}

static void timing() {
    Rig r; r.s.density = 1.f; r.chord(); r.run(32000);
    auto ons = r.ons();
    CHECK(ons.size() == 32);
    for (size_t i = 0; i < ons.size(); ++i) CHECK(std::labs(ons[i].at - (long) i * 1000) <= 1);
    CHECK(r.wellFormed());
    for (int n : { 60, 64, 67, 71 }) r.up(n);
    r.run(2000);
    CHECK(r.balance() == 0);

    // the output does not depend on the block size
    for (int bs : { 1, 37, 512, 4096 }) {
        Rig q; q.s.density = 0.7f; q.s.ratchetAmount = 0.4f; q.s.swing = 0.66f; q.s.warpPattern = 20; q.chord(); q.run(40000, bs);
        Rig p; p.s = q.s; p.chord(); p.run(40000, 256);
        CHECK(q.log.size() == p.log.size());
        for (size_t i = 0; i < std::min(p.log.size(), q.log.size()); ++i)
            CHECK(p.log[i].note == q.log[i].note && p.log[i].on == q.log[i].on && std::labs(p.log[i].at - q.log[i].at) <= 1);
        CHECK(q.wellFormed());
    }

    // swing: at 1/16 the off-beats arrive late
    Rig w; w.s.density = 1.f; w.s.swing = 0.75f; w.chord(); w.run(4000);
    auto o = w.ons();
    CHECK(o.size() == 4 && std::labs(o[1].at - 1500) <= 1 && std::labs(o[2].at - 2000) <= 1);

    // ratchets split the step evenly
    Rig t; t.s.density = 0.f; t.s.ratchetAmount = 1.f; t.s.ratchet = Ratchet::Quad; t.chord(); t.run(2000);
    o = t.ons();
    CHECK(o.size() == 4 && std::labs(o[3].at - 750) <= 1 && t.wellFormed());

    // long and held notes
    Rig l; l.s.warp.length = 4.f; l.s.density = 0.f; l.chord(); l.run(6000);
    CHECK(l.log.size() == 2 && std::labs(l.log[1].at - 4000) <= 1);
    Rig h; h.s.warp.length = kHoldLength; h.s.density = 0.f; h.chord(); h.run(15900);
    CHECK(h.log.size() == 1);
    h.run(600);
    CHECK(h.log.size() == 3 && !h.log[1].on && h.log[2].on && h.wellFormed());

    // humanize only delays, within a fifth of a step
    Rig m; m.s.density = 1.f; m.s.humanize = 1.f; m.chord(); m.run(16000);
    o = m.ons();
    CHECK(o.size() == 16);
    bool moved = false;
    for (size_t i = 0; i < o.size(); ++i) { const long d = o[i].at - (long) i * 1000; CHECK(d >= -1 && d <= 201); moved |= d > 5; }
    CHECK(moved && m.wellFormed());
}

static void hostSync() {
    Rig r; r.host = true; r.pos = 5.5; r.s.density = 0.f; r.chord(); r.run(20000);
    CHECK(!r.ons().empty() && std::labs(r.ons()[0].at - 500) <= 1);       // on the grid, pattern restarts
    Rig q; q.host = true; q.pos = 5.5; q.s.songSync = true; q.s.density = 0.f; q.chord(); q.run(20000);
    CHECK(!q.ons().empty() && std::labs(q.ons()[0].at - 10500) <= 1);     // waits for the song's step 16

    Rig loop; loop.host = true; loop.s.density = 1.f; loop.s.warp.length = kHoldLength; loop.s.weft.length = 3.f;
    loop.chord(); loop.run(8000); loop.pos = 0.0; loop.run(8000);
    loop.host = false; loop.run(3000);
    for (int n : { 60, 64, 67, 71 }) loop.up(n);
    loop.run(8000);
    CHECK(loop.balance() == 0 && loop.wellFormed());
}

static void holdModes() {
    auto size = [](Rig& r) { return r.e.numKeys(); };
    { Rig r; r.s.hold = HoldMode::Add; r.key(60); r.block(64); r.up(60); r.key(64); r.block(64); r.up(64); r.block(64);
      CHECK(size(r) == 2); r.out->clear(); r.e.clearKeys(0, *r.out); CHECK(size(r) == 0); }
    { Rig r; r.s.hold = HoldMode::Replace; r.key(60); r.key(64); r.block(64); r.up(60); r.up(64); r.run(3000);
      CHECK(size(r) == 2); r.key(67); r.run(3000); CHECK(size(r) == 1 && r.wellFormed()); }
    { Rig r; r.s.hold = HoldMode::WhileHeld; r.key(60); r.key(64); r.block(64); r.up(60); r.block(64);
      CHECK(size(r) == 2); r.up(64); r.run(2000); CHECK(size(r) == 0 && r.balance() == 0); }
    { Rig r; r.s.hold = HoldMode::Toggle; r.key(60); r.key(64); r.block(64); r.up(60); r.up(64); r.block(64);
      CHECK(size(r) == 2); r.key(60); r.block(64); r.up(60); CHECK(size(r) == 1); r.key(64); r.run(2000);
      CHECK(size(r) == 0 && r.balance() == 0); }
    { Rig r; r.pedal(true); r.key(60); r.block(64); r.up(60); r.run(2000); CHECK(size(r) == 1);
      r.pedal(false); r.run(2000); CHECK(size(r) == 0 && r.balance() == 0); }
    { Rig r; r.s.hold = HoldMode::Add; r.key(60); r.block(64); r.up(60); r.block(64); r.s.hold = HoldMode::Off; r.block(64);
      CHECK(size(r) == 0 && r.balance() == 0); }
    { Rig r; r.s.hold = HoldMode::Replace; r.key(60); r.block(64); r.up(60); r.block(64); r.out->clear(); r.e.dropLatched(0, *r.out);
      CHECK(size(r) == 0); }
}

static void stress() {
    Rig r; uint32_t x = 12345;
    auto rnd = [&](int n) { x ^= x << 13; x ^= x >> 17; x ^= x << 5; return (int) (x % (uint32_t) n); };
    for (int i = 0; i < 6000; ++i) {
        if (rnd(3) == 0) { const int n = 40 + rnd(30); if (rnd(2)) r.key(n, 1 + rnd(127)); else r.up(n); }
        if (rnd(40) == 0) {
            r.s.hold = (HoldMode) rnd(5); r.s.warpPattern = rnd(64); r.s.shape = rnd(40); r.s.steps = 4 + rnd(61);
            r.s.density = (float) rnd(101) / 100.f; r.s.ratchetAmount = (float) rnd(101) / 100.f; r.s.ratchet = (Ratchet) rnd(7);
            r.s.jumpAmount = (float) rnd(101) / 100.f; r.s.jump = (Jump) rnd(7); r.s.humanize = (float) rnd(101) / 100.f;
            r.s.warp.length = 0.1f * (float) (1 + rnd(45)); r.s.weft.length = 0.1f * (float) (1 + rnd(45));
            r.host = rnd(2) == 0; r.s.songSync = rnd(2) == 0; r.s.swing = 0.5f + 0.01f * (float) rnd(26); r.s.shift = rnd(33) - 16;
        }
        r.inc = 0.0005 + 0.0001 * rnd(20);
        r.block(1 + rnd(1024));
    }
    r.s.hold = HoldMode::Off; r.pedal(false);
    for (int n = 0; n < 128; ++n) r.up(n);
    r.run(20000);
    CHECK(r.balance() == 0 && r.wellFormed());
}

int main() {
    patternsAndShapes(); layers(); modifiers(); timing(); hostSync(); holdModes(); stress();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
