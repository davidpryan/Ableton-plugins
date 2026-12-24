#include "Engine/LaneEngine.h"
#include <cmath>
#include <cstdio>
#include <vector>

using namespace dl;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)

static std::vector<Hit> hits(const Bank& b, double start, double end, Settings s = {}, int pattern = 0) {
    std::vector<Hit> v(8192);
    v.resize((size_t) collectHits(b, pattern, s, start, end, v.data(), (int) v.size()));
    return v;
}
static bool near(double a, double b) { return std::abs(a - b) < 1e-9; }

int main() {
    Bank b;
    CHECK(hits(b, 0, 16).empty());
    auto& kick = b.patterns[0].lanes[0];
    for (int i = 0; i < 16; i += 4) kick.steps[(size_t) i].on = 1;
    auto h = hits(b, 0, 4);
    CHECK(h.size() == 4 && near(h[1].time, 1.0) && h[0].note == 36);

    // block-by-block gives the same hits as one long render, with none lost or doubled
    auto& hat = b.patterns[0].lanes[3];
    for (auto& s : hat.steps) { s.on = 1; s.repeat = 3; s.chance = 60; }
    hat.length = 11; hat.slide = -30; hat.direction = PingPong;
    Settings sw; sw.shuffle = 0.7f;
    const auto whole = hits(b, 0, 32, sw);
    std::vector<Hit> pieces;
    const double block = 0.0371;
    for (double t = 0; t < 32; ) {
        const double e = std::min(32.0, t + block);
        for (auto& x : hits(b, t, e, sw)) pieces.push_back(x);
        t = e;
    }
    CHECK(pieces.size() == whole.size());
    for (size_t i = 0; i < whole.size() && i < pieces.size(); ++i)
        CHECK(near(whole[i].time, pieces[i].time) && whole[i].lane == pieces[i].lane);

    // directions
    Lane l; l.length = 4;
    l.direction = Reverse;  CHECK(stepForTick(l, 1, 0, 0) == 3 && stepForTick(l, 1, 0, 5) == 2);
    l.direction = PingPong; const int pp[] = { 0, 1, 2, 3, 2, 1, 0, 1 };
    for (int i = 0; i < 8; ++i) CHECK(stepForTick(l, 1, 0, i) == pp[i]);
    l.direction = Random;
    for (int i = 0; i < 200; ++i) { const int s = stepForTick(l, 9, 2, i); CHECK(s >= 0 && s < 4 && s == stepForTick(l, 9, 2, i)); }
    l.length = 1; l.direction = PingPong; CHECK(stepForTick(l, 1, 0, 7) == 0);

    // length and rate give polyrhythms
    Bank p;
    auto& a = p.patterns[0].lanes[1];
    a.length = 3; a.steps[0].on = 1; a.rate = 3; // every 1.5 beats
    h = hits(p, 0, 6);
    CHECK(h.size() == 4 && near(h[1].time, 1.5) && near(h[3].time, 4.5));

    // repeats split the step
    a.length = 16; a.rate = kDefaultRate; a.steps[0].repeat = 4;
    h = hits(p, 0, 0.25);
    CHECK(h.size() == 4 && near(h[1].time, 0.0625) && h[1].velocity < h[0].velocity);

    // chance: 0 never, 50 about half
    a.steps[0].repeat = 1; a.length = 1;
    a.steps[0].chance = 0;  CHECK(hits(p, 0, 100).empty());
    a.steps[0].chance = 50; const auto half = hits(p, 0, 500).size(); CHECK(half > 850 && half < 1150);

    // mute and solo
    Settings m; m.muteMask = 1; CHECK(hits(b, 0, 1, m)[0].lane != 0);
    m.soloMask = 1; for (auto& x : hits(b, 0, 4, m)) CHECK(x.lane == 0);

    // patterns are independent
    CHECK(hits(b, 0, 4, {}, 1).empty());

    // tools
    Lane t; t.steps[0].on = 1; t.length = 8; shiftLane(t, -1); CHECK(t.steps[7].on && !t.steps[0].on);
    Lane al; al.steps[0].on = al.steps[1].on = al.steps[2].on = 1; alterLane(al, 5);
    int on = 0; for (auto& s : al.steps) on += s.on; CHECK(on == 3);
    Lane r; randomiseLane(r, 3, 42);
    for (auto& s : r.steps) CHECK(s.velocity >= 1 && s.velocity <= 127 && s.repeat <= kMaxRepeat);

    // state round trip and bad input
    b.seed = 77; b.notes[2] = 70; b.patterns[7].lanes[7].slide = -12;
    Bank back;
    CHECK(bankFromString(bankToString(b), back));
    CHECK(bankToString(back) == bankToString(b));
    Bank untouched; CHECK(!bankFromString("nonsense", untouched));
    CHECK(!bankFromString("DL1 3 1 2", untouched) && untouched.seed == 1);

    // midi export: header, balanced notes
    const auto f = exportMidiFile(b, 0, {}, 2, 120.0, 10);
    CHECK(f.size() > 40 && f[0] == 'M' && f[14] == 'M');
    int ons = 0, offs = 0;
    for (size_t i = 22; i + 2 < f.size(); ++i) { if (f[i] == 0x99) ++ons; if (f[i] == 0x89) ++offs; }
    CHECK(ons > 0 && ons == offs);

    std::printf(failures ? "%d failure(s)\n" : "all engine tests passed\n", failures);
    return failures ? 1 : 0;
}
