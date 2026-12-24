// Engine tests (no JUCE).
#include "Engine/ShaperEngine.h"
#include <cstdio>
#include <memory>
#include <random>
#include <vector>

using namespace shaper;

static int failures = 0;
#define CHECK(c) do { if (!(c)) { ++failures; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

struct Rig {
    Engine e;
    Settings s;
    std::unique_ptr<EventList> out = std::make_unique<EventList>();
    std::vector<Event> log;     // offsets are absolute samples
    long long time = 0;
    std::array<std::array<int, 128>, 17> sounding {};
    bool balanced = true;

    void run(int n, std::vector<InEvent> in = {}) {
        out->clear();
        e.process(s, n, in.data(), (int) in.size(), *out);
        collect(n);
    }
    void collect(int n) {
        for (int i = 0; i < out->n; ++i) {
            auto ev = out->e[(size_t) i];
            auto& c = sounding[(size_t) ev.channel][(size_t) ev.note];
            c += ev.on ? 1 : -1;
            if (c < 0 || c > 1) balanced = false;
            ev.offset += (int) time;
            log.push_back(ev);
        }
        time += n;
    }
    void on(int note, int vel = 100) { run(100, { { InEvent::NoteOn, 0, note, vel } }); }
    void off(int note) { run(100, { { InEvent::NoteOff, 0, note, 0 } }); }
    bool isOn(int note, int ch = 1) const { return sounding[(size_t) ch][(size_t) note] > 0; }
    int ringing() const { int n = 0; for (auto& c : sounding) for (int v : c) n += v; return n; }
};

static void passThrough() {
    Rig r;
    r.run(128, { { InEvent::NoteOn, 7, 60, 90 }, { InEvent::NoteOff, 50, 60, 0 } });
    CHECK(r.log.size() == 2);
    CHECK(r.log[0].on && r.log[0].offset == 7 && r.log[0].note == 60 && r.log[0].velocity == 90);
    CHECK(!r.log[1].on && r.log[1].offset == 50);
}

static void pitchAndVelocity() {
    Settings s;
    s.pitchOn = true; s.semitones = 7; s.octaveOn = true; s.octave = -1;
    CHECK(shapePitch(s, 60) == 55);
    s.octave = -3; CHECK(shapePitch(s, 0) == 7);       // folded back into range
    s.pitchMode = PitchMode::Fixed; s.fixedNote = 36; s.octaveOn = false;
    CHECK(shapePitch(s, 90) == 36);
    s.velOn = true; s.velOffset = -200; CHECK(shapeVelocity(s, 100) == 1);
    s.velMode = VelMode::Scale; s.velScale = 50; CHECK(shapeVelocity(s, 100) == 50);
    s.velScale = 800; CHECK(shapeVelocity(s, 100) == 127);
    s.velCeiling = 90; s.velFloor = 40; CHECK(shapeVelocity(s, 100) == 90); CHECK(shapeVelocity(s, 1) == 40);
    s.velMode = VelMode::Fixed; s.velFixed = 64; CHECK(shapeVelocity(s, 3) == 64);
    for (int v = 1; v <= 127; ++v) CHECK(curveValue(Settings().curve, v) == v);
    CHECK(curveValue({ 1, 80, 100, 115, 127 }, 32) == 80);
}

static void sieveOrders() {
    for (int order = 0; order < 3; ++order) {
        Rig r;
        r.s.order = (Order) order;
        r.s.pitchSieve = true; r.s.lowNote = 60; r.s.highNote = 72;
        r.s.pitchOn = true; r.s.semitones = 12;
        r.on(62);       // inside before the shift, outside after it
        r.on(50);       // outside before, inside after
        if (order == 0) { CHECK(r.isOn(74)); CHECK(r.ringing() == 1); }
        if (order == 1) { CHECK(r.isOn(62)); CHECK(r.ringing() == 1); }
        if (order == 2) { CHECK(r.isOn(74)); CHECK(r.isOn(50)); }
        r.off(62); r.off(50);
        CHECK(r.ringing() == 0); CHECK(r.balanced);
    }
    Rig r;
    r.s.velSieve = true; r.s.lowVel = 80; r.s.spillChannel = 2;
    r.on(60, 40); r.on(62, 100);
    CHECK(r.isOn(60, 2)); CHECK(r.isOn(62, 1));
    r.s.velInvert = true; r.on(64, 40); CHECK(r.isOn(64, 1));
    r.off(60); r.off(62); r.off(64); CHECK(r.ringing() == 0);
}

static void lengths() {
    Rig r;
    r.s.lengthOn = true; r.s.lengthSamples = 250; r.s.lengthMode = LengthMode::Fixed;
    r.on(60); CHECK(r.isOn(60));
    r.run(1000); CHECK(!r.isOn(60)); CHECK(r.log.back().offset == 250);
    r.off(60); CHECK(r.log.size() == 2);

    Rig mn;
    mn.s.lengthOn = true; mn.s.lengthSamples = 250; mn.s.lengthMode = LengthMode::Minimum;
    mn.on(60); mn.off(60); CHECK(mn.isOn(60)); mn.run(100); CHECK(!mn.isOn(60)); CHECK(mn.log.back().offset == 250);
    mn.log.clear(); mn.on(62); mn.run(1000); CHECK(mn.isOn(62)); mn.off(62); CHECK(!mn.isOn(62));

    Rig mx;
    mx.s.lengthOn = true; mx.s.lengthSamples = 250; mx.s.lengthMode = LengthMode::Maximum;
    mx.on(60); mx.off(60); CHECK(!mx.isOn(60)); CHECK(mx.log.back().offset == 100);
    mx.on(62); mx.run(1000); CHECK(!mx.isOn(62)); CHECK(mx.log.back().offset == 200 + 250);
}

static void nudge() {
    Rig r;
    r.s.nudgeOn = true; r.s.nudgeSamples = 130;
    r.on(60); CHECK(r.log.empty());
    r.off(60); CHECK(r.isOn(60)); CHECK(r.log[0].offset == 130);
    r.run(100); CHECK(!r.isOn(60)); CHECK(r.log.back().offset == 230);
}

static void voiceLimit() {
    auto play = [](Priority p, int a, int b, int c) {
        auto r = std::make_unique<Rig>();
        r->s.polyOn = true; r->s.voices = 2; r->s.priority = p;
        r->on(a); r->on(b); r->on(c);
        CHECK(r->balanced);
        return r;
    };
    auto f = play(Priority::First, 60, 64, 67); CHECK(f->isOn(60) && f->isOn(64) && !f->isOn(67));
    auto l = play(Priority::Last, 60, 64, 67);  CHECK(!l->isOn(60) && l->isOn(64) && l->isOn(67));
    auto lo = play(Priority::Low, 64, 67, 60);  CHECK(lo->isOn(60) && lo->isOn(64) && !lo->isOn(67));
    auto hi = play(Priority::High, 64, 67, 60); CHECK(hi->isOn(64) && hi->isOn(67) && !hi->isOn(60));

    Rig r;
    r.s.polyOn = true; r.s.voices = 1; r.s.spillChannel = 3;
    r.on(60); r.on(64);
    CHECK(r.isOn(64, 1)); CHECK(r.isOn(60, 3)); CHECK(r.ringing() == 2);
    r.off(60); r.off(64); CHECK(r.ringing() == 0); CHECK(r.balanced);
}

static void hold() {
    Rig r;
    r.s.holdOn = true; r.s.holdMode = HoldMode::Chord;
    r.on(60); r.on(64); r.off(60); r.off(64);
    CHECK(r.isOn(60) && r.isOn(64));
    r.on(65); CHECK(!r.isOn(60) && !r.isOn(64) && r.isOn(65));
    r.off(65); r.s.holdOn = false; r.run(100); CHECK(r.ringing() == 0);

    Rig l;
    l.s.holdOn = true; l.s.holdMode = HoldMode::Latch;
    l.on(60); l.off(60); CHECK(l.isOn(60));
    l.on(60); CHECK(!l.isOn(60)); l.off(60); CHECK(l.ringing() == 0);

    Rig a;
    a.s.holdOn = true; a.s.holdMode = HoldMode::All;
    a.on(60); a.off(60); a.on(62); a.off(62); CHECK(a.ringing() == 2);
    a.e.process(a.s, 0, nullptr, 0, *a.out);
    a.out->clear(); a.e.dropHeld(a.s, 0, *a.out); a.collect(0); CHECK(a.ringing() == 0);
}

static void sharedPitch() {
    Rig r;
    r.s.pitchOn = true; r.s.pitchMode = PitchMode::Fixed; r.s.fixedNote = 36;
    r.on(60); r.on(62); r.off(60); CHECK(r.isOn(36)); r.off(62); CHECK(!r.isOn(36));
}

// Random settings and playing: every note-on must be matched once everything is let go.
static void fuzz() {
    std::mt19937 rng(7);
    auto rnd = [&](int n) { return (int) (rng() % (unsigned) n); };
    for (int round = 0; round < 3000; ++round) {
        Rig r;
        auto& s = r.s;
        auto shuffle = [&] {
            s.order = (Order) rnd(3);
            s.pitchSieve = rnd(2); s.lowNote = 50 + rnd(10); s.highNote = 60 + rnd(10);
            s.velSieve = rnd(3) == 0; s.lowVel = 1 + rnd(80);
            s.pitchOn = rnd(2); s.pitchMode = (PitchMode) rnd(2); s.semitones = rnd(25) - 12;
            s.lengthOn = rnd(2); s.lengthMode = (LengthMode) rnd(3); s.lengthSamples = 1 + rnd(300);
            s.polyOn = rnd(2); s.voices = 1 + rnd(4); s.priority = (Priority) rnd(4);
            s.holdOn = rnd(3) == 0; s.holdMode = (HoldMode) rnd(3);
            s.nudgeOn = rnd(3) == 0; s.nudgeSamples = rnd(200);
            s.spillChannel = rnd(2) ? 1 + rnd(3) : 0; s.channel = 1 + rnd(2);
        };
        shuffle();
        for (int block = 0; block < 60; ++block) {
            if (rnd(10) == 0) shuffle();
            std::vector<InEvent> in;
            int at = 0;
            for (int k = rnd(4); k > 0; --k) {
                at = std::min(127, at + rnd(40));
                in.push_back({ rnd(2) ? InEvent::NoteOn : InEvent::NoteOff, at, 55 + rnd(12), 1 + rnd(127) });
            }
            r.run(128, in);
        }
        s.holdOn = false;
        std::vector<InEvent> offs;
        for (int n = 55; n < 67; ++n) offs.push_back({ InEvent::NoteOff, 0, n, 0 });
        r.run(128, offs);
        r.run(1000);
        CHECK(r.ringing() == 0);
        CHECK(r.balanced);
        if (failures > 0) return;
    }
}

int main() {
    passThrough(); pitchAndVelocity(); sieveOrders(); lengths(); nudge(); voiceLimit(); hold(); sharedPitch(); fuzz();
    std::printf(failures ? "%d failures\n" : "all engine tests passed\n", failures);
    return failures ? 1 : 0;
}
