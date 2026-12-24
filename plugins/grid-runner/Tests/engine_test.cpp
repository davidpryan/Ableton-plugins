#include "../Source/Engine/GridEngine.h"
#include "../Source/Presets.h"
#include <cmath>
#include <cstdio>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace gr;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

struct Ev { Event::Type type; double beat; int d1, d2; };

// Runs the scheduler in blocks and returns every event with its beat position.
static std::vector<Ev> run(const Bank& bank, Settings s, double beats, int block, Scheduler& sch, double start = 0.0) {
    const double bps = 120.0 / 60.0 / 48000.0;
    std::vector<Ev> out;
    auto ev = std::make_unique<EventList>();
    double pos = start;
    while (pos < start + beats - 1e-9) {
        const int n = std::min(block, (int) std::llround((start + beats - pos) / bps));
        if (n <= 0) break;
        ev->clear();
        sch.process(bank, s, pos, bps, n, true, *ev);
        for (int i = 0; i < ev->n; ++i) {
            const auto& e = ev->e[(size_t) i];
            out.push_back({ e.type, pos + e.sampleOffset * bps, e.data1, e.data2 });
        }
        pos += n * bps;
    }
    return out;
}
static std::vector<Ev> only(const std::vector<Ev>& v, Event::Type t) {
    std::vector<Ev> r; for (auto& e : v) if (e.type == t) r.push_back(e); return r;
}
static bool near(double a, double b) { return std::abs(a - b) < 1e-3; }

int main() {
    auto bank = std::make_unique<Bank>();
    Settings s; s.curveOn = false;
    auto& p = bank->p[0];
    p.length = 4;
    p.steps[0] = { 12, 100, true, false };
    p.steps[2] = { 19, 50, true, false };

    for (int block : { 17, 64, 512, 4096 }) {          // timing does not depend on block size
        Scheduler sch;
        auto ev = run(*bank, s, 2.0, block, sch);
        auto on = only(ev, Event::NoteOn), off = only(ev, Event::NoteOff);
        CHECK(on.size() == 4);
        CHECK(off.size() == 4);
        if (on.size() == 4 && off.size() == 4) {
            CHECK(near(on[0].beat, 0.0)); CHECK(on[0].d1 == 48); CHECK(on[0].d2 == 100);
            CHECK(near(on[1].beat, 0.5)); CHECK(on[1].d1 == 55); CHECK(on[1].d2 == 50);
            CHECK(near(on[2].beat, 1.0));
            CHECK(near(off[0].beat, 0.25 * 0.6));
        }
    }
    {   // tie on the same pitch: one long note
        Bank b = *bank; auto& q = b.p[0];
        q.steps[0] = { 12, 100, true, true }; q.steps[1] = { 12, 100, true, false }; q.steps[2].gate = false;
        Scheduler sch; auto ev = run(b, s, 1.0, 256, sch);
        auto on = only(ev, Event::NoteOn), off = only(ev, Event::NoteOff);
        CHECK(on.size() == 1); CHECK(off.size() == 1);
        if (!off.empty()) CHECK(near(off[0].beat, 0.25 + 0.25 * 0.6));
    }
    {   // tie into another pitch: legato, new note starts before the old one ends
        Bank b = *bank; auto& q = b.p[0];
        q.steps[0] = { 12, 100, true, true }; q.steps[1] = { 24, 100, true, false }; q.steps[2].gate = false;
        Scheduler sch; auto ev = run(b, s, 1.0, 256, sch);
        CHECK(ev.size() == 4);
        if (ev.size() == 4) { CHECK(ev[1].type == Event::NoteOn && ev[1].d1 == 60); CHECK(ev[2].type == Event::NoteOff && ev[2].d1 == 48); }
    }
    {   // tie into a rest ends at the rest
        Bank b = *bank; b.p[0].steps[0].tie = true; b.p[0].steps[2].gate = false;
        Scheduler sch; auto off = only(run(b, s, 1.0, 100, sch), Event::NoteOff);
        CHECK(off.size() == 1); if (!off.empty()) CHECK(near(off[0].beat, 0.25));
    }
    {   // swing delays every second step
        Bank b = *bank; b.p[0].steps[1] = { 5, 100, true, false };
        Settings sw = s; sw.swing = 0.9f;
        Scheduler sch; auto on = only(run(b, sw, 1.0, 333, sch), Event::NoteOn);
        CHECK(on.size() == 3); if (on.size() == 3) CHECK(near(on[1].beat, 0.25 + 0.25 * 0.3));
    }
    {   // pattern change waits for the end of the pattern
        Bank b = *bank; b.p[1] = b.p[0]; b.p[1].steps[0].pitch = 0; b.p[1].steps[2].pitch = 1;
        Scheduler sch; run(b, s, 0.5, 128, sch);
        Settings n = s; n.pattern = 1;
        auto on = only(run(b, n, 1.5, 128, sch, 0.5), Event::NoteOn);
        CHECK(on.size() == 3);
        if (on.size() == 3) { CHECK(on[0].d1 == 55); CHECK(on[1].d1 == 36); CHECK(near(on[1].beat, 1.0)); }
    }
    {   // switching to a pattern with another rate stays on the song grid
        Bank b = *bank; b.p[1] = b.p[0]; b.p[1].rate = 2;
        Scheduler sch; run(b, s, 0.5, 128, sch);
        Settings n = s; n.pattern = 1;
        auto on = only(run(b, n, 3.5, 128, sch, 0.5), Event::NoteOn);
        CHECK(on.size() >= 2);
        if (on.size() >= 2) { CHECK(near(on[1].beat, 1.0)); }
    }
    {   // stop releases the note; mute gives no notes
        Scheduler sch; run(*bank, s, 0.05, 64, sch);
        auto ev = std::make_unique<EventList>(); sch.allOff(3, *ev);
        CHECK(ev->n == 1 && ev->e[0].type == Event::NoteOff);
        Settings m = s; m.mute = true; Scheduler s2;
        CHECK(only(run(*bank, m, 2.0, 256, s2), Event::NoteOn).empty());
    }
    {   // curve: stepped sends on change only, smooth glides
        Bank b = *bank; auto& q = b.p[0]; q.curve = {}; q.curve[0] = 1.f; q.curve[1] = 1.f;
        Settings c = s; c.curveOn = true; c.cc = 20;
        Scheduler sch; auto cc = only(run(b, c, 1.0, 256, sch), Event::Control);
        CHECK(cc.size() == 2);
        if (cc.size() == 2) { CHECK(cc[0].d1 == 20 && cc[0].d2 == 127); CHECK(cc[1].d2 == 0 && near(cc[1].beat, 0.5)); }
        q.smooth = true; Scheduler s2;
        CHECK(only(run(b, c, 1.0, 256, s2), Event::Control).size() > 30);
    }
    {   // tools
        Pattern q; q.length = 8; q.steps[0] = { 7, 90, true, false };
        shiftSteps(q, 1); CHECK(q.steps[1].gate && !q.steps[0].gate);
        shiftSteps(q, -1); CHECK(q.steps[0].gate);
        shiftSteps(q, -1); CHECK(q.steps[7].gate);
        transposePattern(q, 100); CHECK(q.steps[7].pitch == kMaxPitch);
        randomizeNotes(q, 2, 12, 36, 0.8f, 0.2f, 5);
        for (int i = 0; i < q.length; ++i) { CHECK(inScale(2, q.steps[(size_t) i].pitch)); CHECK(q.steps[(size_t) i].pitch >= 12 && q.steps[(size_t) i].pitch <= 36); }
        std::multiset<int> a, c; for (int i = 0; i < 8; ++i) a.insert(q.steps[(size_t) i].pitch);
        alterPattern(q, 9); for (int i = 0; i < 8; ++i) c.insert(q.steps[(size_t) i].pitch);
        CHECK(a == c);
        Pattern d; CHECK(decode(d, encode(q))); CHECK(encode(d) == encode(q));
        q.direction = 2; CHECK(stepIndexFor(q, 7) == 7); CHECK(stepIndexFor(q, 8) == 6); CHECK(stepIndexFor(q, 14) == 0);
        q.direction = 1; CHECK(stepIndexFor(q, 0) == 7);
    }
    {   // every factory preset: unique name, valid data, no stuck notes
        std::set<std::string> names;
        for (const auto& f : factoryPresets()) {
            CHECK(names.insert(f.name).second);
            for (int k = 0; k < 8; ++k) {
                const auto& q = f.bank.p[(size_t) k];
                CHECK(q.length >= 1 && q.length <= kMaxSteps);
                for (auto& st : q.steps) CHECK(st.pitch <= kMaxPitch);
                Scheduler sch; Settings x; x.pattern = k;
                auto ev = run(f.bank, x, 16.0, 480, sch);
                auto end = std::make_unique<EventList>(); sch.allOff(0, *end);
                CHECK((int) only(ev, Event::NoteOn).size() - (int) only(ev, Event::NoteOff).size() == end->n);
            }
        }
        CHECK(names.size() >= 20);
    }
    std::printf(failures ? "%d failures\n" : "all engine tests passed\n", failures);
    return failures ? 1 : 0;
}
