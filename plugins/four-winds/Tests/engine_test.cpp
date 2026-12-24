#include "../Source/Engine/WindsEngine.h"
#include "../Source/Presets.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

using namespace fw;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

struct Ev { bool on; double beat; int pitch, vel, channel, line; };

static std::vector<Ev> run(const Settings& s, double beats, int block, const Take& take = {}) {
    const double bps = 120.0 / 60.0 / 48000.0;
    auto sch = std::make_unique<Scheduler>();
    auto ev = std::make_unique<EventList>();
    std::vector<Ev> out;
    auto collect = [&](double at) {
        for (int i = 0; i < ev->n; ++i) {
            const auto& e = ev->e[(size_t) i];
            out.push_back({ e.type == Event::NoteOn, at + e.sampleOffset * bps, e.data1, e.data2, e.channel, e.line });
        }
        ev->clear();
    };
    const long total = std::lround(beats / bps);
    for (long done = 0; done < total; done += block) {
        const int n = (int) std::min<long>(block, total - done);
        sch->process(s, take, done * bps, bps, n, *ev);
        collect(done * bps);
    }
    sch->allOff(0, *ev);
    collect(beats);
    return out;
}
static std::vector<Ev> ons(const std::vector<Ev>& v) { std::vector<Ev> r; for (auto& e : v) if (e.on) r.push_back(e); return r; }
static std::string key(const std::vector<Ev>& v) {
    std::string s;
    for (auto& e : ons(v)) s += std::to_string(std::lround(e.beat * 480)) + ":" + std::to_string(e.pitch) + ":" + std::to_string(e.vel) + " ";
    return s;
}
// every note-on has a later note-off and no pitch is started twice while sounding
static bool balanced(const std::vector<Ev>& v) {
    std::map<int, bool> held;
    for (auto& e : v) {
        const int k = e.channel * 128 + e.pitch;
        if (e.on == held[k]) return false;
        held[k] = e.on;
    }
    for (auto& h : held) if (h.second) return false;
    return true;
}
static int maxHeld(const std::vector<Ev>& v) {
    int n = 0, m = 0;
    for (auto& e : v) { n += e.on ? 1 : -1; m = std::max(m, n); }
    return m;
}

int main() {
    Settings s;
    for (int i = 1; i < kLines; ++i) s.line[(size_t) i].on = false;

    {   // four on the floor: Euclid 4 over 16 sixteenths, all on the base note
        for (int block : { 17, 64, 512, 4096 }) {
            const auto ev = run(s, 8.0, block);
            const auto on = ons(ev);
            CHECK(on.size() == 8);
            for (size_t i = 0; i < on.size(); ++i) { CHECK(std::abs(on[i].beat - (double) i) < 1e-3); CHECK(on[i].pitch == 60); }
            CHECK(balanced(ev));
        }
    }
    {   // Euclidean spacing
        std::string p; for (int i = 0; i < 8; ++i) p += euclidHit(i, 3, 8) ? 'x' : '.';
        CHECK(p == "x..x..x.");
    }
    Settings v = s;
    v.line[0].density = 9; v.line[0].pitchVary = 1.f; v.line[0].high = 12; v.line[0].low = 7;
    v.line[0].patVary = 0.4f; v.line[0].velVary = 0.5f;
    {   // repeatable, independent of block size; variation number changes it
        CHECK(key(run(v, 16.0, 64)) == key(run(v, 16.0, 64)));
        CHECK(key(run(v, 16.0, 64)) == key(run(v, 16.0, 1021)));
        Settings w = v; w.variation = 2;
        CHECK(key(run(v, 16.0, 256)) != key(run(w, 16.0, 256)));
    }
    {   // evolve: cycles differ; off: they repeat
        auto notes = std::make_unique<NoteList>();
        auto sig = [&](const Settings& x, int c, const Take& t) {
            cycleNotes(x, t, c, *notes);
            std::string r;
            for (int i = 0; i < notes->n; ++i) { const auto& n = notes->v[(size_t) i]; r += std::to_string(std::lround(n.pos * 480)) + ":" + std::to_string(n.semis) + " "; }
            return r;
        };
        CHECK(sig(v, 0, {}) != sig(v, 1, {}));
        Settings w = v; w.evolve = false;
        CHECK(sig(w, 0, {}) == sig(w, 5, {}));
        // freeze: a full-cycle take replays unchanged, even after knob changes
        Settings f = v; f.freezeStart = 0; f.freezeLen = 16;
        const Take t = captureTake(f, 3);
        const auto frozen = sig(f, 7, t);
        CHECK(frozen == sig(v, 3, {}));
        Settings g = f; g.variation = 500; g.line[0].density = 2;
        CHECK(sig(g, 9, t) == frozen);
        g.line[0].freezable = false;
        CHECK(sig(g, 9, t) != frozen);
        // half a cycle frozen: that half is stable, the rest moves
        Settings h = v; h.freezeLen = 8;
        cycleNotes(h, t, 1, *notes);
        for (int i = 0; i < notes->n; ++i) CHECK(notes->v[(size_t) i].frozen == (notes->v[(size_t) i].pos < 2.0 - 1e-9));
    }
    {   // pitch stays in range and in scale
        Settings w = v; w.scale = 10; w.toScale = true;
        for (auto& e : ons(run(w, 32.0, 512))) { CHECK(e.pitch >= 52 && e.pitch <= 72); CHECK(inScale(10, e.pitch - 60)); }
        Settings z = v; z.line[0].pitchVary = 0.f;
        for (auto& e : ons(run(z, 8.0, 512))) CHECK(e.pitch == 60);
    }
    {   // shift moves the line by sixteenths, shuffle delays the off steps
        Settings w = s; w.line[0].shift = 1;
        const auto on = ons(run(w, 4.0, 300));
        CHECK(!on.empty() && std::abs(on[0].beat - 0.25) < 1e-3);
        Settings sh = s; sh.line[0].rate = 8; sh.line[0].density = 16; sh.line[0].length = 0.5f;
        const auto o = ons(run(sh, 1.0, 100));
        CHECK(o.size() == 4 && std::abs(o[1].beat - (0.25 + 0.25 / 3.0)) < 1e-3);
    }
    {   // cycle restart: a 3-step line starts again at the cycle length
        Settings w = s; w.line[0].steps = 3; w.line[0].density = 1; w.globalSteps = 8;
        const auto on = ons(run(w, 4.0, 256));
        std::vector<double> want { 0.0, 0.75, 1.5, 2.0, 2.75, 3.5 };
        CHECK(on.size() == want.size());
        for (size_t i = 0; i < std::min(on.size(), want.size()); ++i) CHECK(std::abs(on[i].beat - want[i]) < 1e-3);
    }
    {   // overlapping notes on one pitch join into one
        Settings w = s; w.line[0].length = 2.f; w.line[0].density = 16;
        const auto ev = run(w, 4.0, 128);
        CHECK(ons(ev).size() == 1);
        CHECK(balanced(ev));
    }
    {   // output modes
        Settings w = s;
        for (int i = 0; i < 3; ++i) { auto& l = w.line[(size_t) i]; l = Line {}; l.offset = i * 7; l.length = 0.9f; }
        CHECK(maxHeld(run(w, 4.0, 64)) == 3);
        for (int mode = 1; mode < kNumOutputs; ++mode) {
            w.output = mode;
            const auto ev = run(w, 4.0, 64);
            CHECK(balanced(ev));
            CHECK(maxHeld(ev) == 1);
            const auto on = ons(ev);
            CHECK(!on.empty());
            if (mode == 1) CHECK(on[0].pitch > 70);
            if (mode == 2 || mode == 4) CHECK(on[0].pitch == 60);
        }
    }
    {   // a channel per line, and mute
        Settings w = s; w.line[1] = Line {}; w.line[1].offset = 12; w.split = true; w.channel = 3;
        for (auto& e : ons(run(w, 2.0, 200))) CHECK(e.channel == 3 + e.line);
        w.mute = true;
        CHECK(run(w, 2.0, 200).empty());
    }
    {   // factory presets: unique names, all make balanced notes, survive the fastest settings
        std::set<std::string> names;
        for (const auto& f : factoryPresets()) {
            names.insert(f.name);
            const auto ev = run(f.settings, 16.0, 512);
            CHECK(!ons(ev).empty());
            CHECK(balanced(ev));
        }
        CHECK(names.size() == factoryPresets().size());
        CHECK(factoryPresets().size() >= 20);
        Settings w;
        for (auto& l : w.line) { l = Line {}; l.rate = 13; l.density = 32; l.steps = 32; l.pitchVary = 1.f; l.low = 24; l.high = 24; }
        w.globalSteps = 32;
        CHECK(balanced(run(w, 16.0, 8192)));
    }
    std::printf(failures == 0 ? "All tests passed\n" : "%d failures\n", failures);
    return failures == 0 ? 0 : 1;
}
