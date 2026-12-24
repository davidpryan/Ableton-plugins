// JUCE-free engine tests.
#include "Engine/WalkerEngine.h"
#include <cstdio>
#include <cmath>
#include <initializer_list>
#include <utility>

static int failures = 0;
#define CHECK(x) do { if (!(x)) { std::printf("FAIL line %d: %s\n", __LINE__, #x); ++failures; } } while (0)

using namespace lw;

static int hits(bool off, int bank, int g) { int n = 0; for (int s = 0; s < 16; ++s) n += grooveHit(off, bank, g, s); return n; }

static void checkLoop(const Loop& l) {
    for (int i = 0; i < l.count; ++i) {
        const auto& n = l.notes[(size_t) i];
        CHECK(n.pitch >= 0 && n.pitch <= 127 && n.velocity >= 1 && n.velocity <= 127 && n.length > 0);
        CHECK(n.start >= 0 && n.start < l.length);
        if (i + 1 < l.count) {
            const auto& m = l.notes[(size_t) i + 1];
            CHECK(m.start > n.start);
            if (m.pitch == n.pitch) CHECK(n.start + n.length <= m.start + 1e-9);
        }
    }
}

int main() {
    // grooves: busier as the number rises, on-beat always has the downbeat, off-beat 0 is silent
    for (int bank = 0; bank < kNumBanks; ++bank) {
        for (int g = 4; g < kNumGrooves; g += 4) {
            CHECK(hits(false, bank, g) >= hits(false, bank, g - 4));
            CHECK(hits(true, bank, g) >= hits(true, bank, g - 4));
        }
        for (int g = 0; g < kNumGrooves; ++g) CHECK(grooveHit(false, bank, g, 0));
        CHECK(hits(true, bank, 0) == 0);
        CHECK(hits(false, bank, 63) == 16 && hits(true, bank, 63) == 16);
    }

    CHECK(applyMinorness(11, 0) == 11 && applyMinorness(11, 1) == 10);
    CHECK(applyMinorness(4, 1) == 4 && applyMinorness(4, 2) == 3);
    CHECK(applyMinorness(9, 3) == 8 && applyMinorness(2, 4) == 1 && applyMinorness(2, 3) == 2);
    CHECK(applyMinorness(16, 2) == 15 && applyMinorness(-1, 1) == -2);
    CHECK(degreeToSemitones(7, 0) == 12 && degreeToSemitones(9, 0) == 16 && degreeToSemitones(-3, 0) == -5);

    Settings s;
    Edits none;
    Performance p;
    const Loop a = render(s, none, p), b = render(s, none, p);
    CHECK(a.count > 0 && a.count == b.count && a.length == 4.0);
    CHECK(a.notes[0].start == 0.0 && a.notes[0].pitch == s.root);
    checkLoop(a);

    // movement 0 and range 0 both give a root-only line
    for (auto [movement, range] : { std::pair<float, float> { 0.f, 1.f }, { 1.f, 0.f } }) {
        Settings r = s; r.movement = movement; r.range = range;
        const Loop l = render(r, none, p);
        for (int i = 0; i < l.count; ++i) CHECK(l.notes[(size_t) i].pitch == r.root);
    }

    // velocity 0 removes a note type
    Settings onOnly = s; onOnly.offVel = 0;
    const Loop o = render(onOnly, none, p);
    for (int i = 0; i < o.count; ++i) CHECK(o.notes[(size_t) i].step % 2 == 0);

    // variation adds notes where the shape is high
    Settings v = s; v.onGroove = 10; v.offGroove = 5; v.shape = 0; v.onVary = 1.f; v.offVary = 1.f;
    Settings plain = v; plain.onVary = plain.offVary = 0.f;
    CHECK(render(v, none, p).count > render(plain, none, p).count);

    // accents and slides
    Settings acc = s; acc.accent = 1.f; acc.slide = 0.f;
    for (const auto& st : generate(acc)) CHECK(st.velocity > 0);
    Settings noAcc = s; noAcc.accent = 0.f;
    for (const auto& st : generate(noAcc)) CHECK(st.velocity <= kAccentThreshold);
    Settings sl = s; sl.slide = 1.f; sl.movement = 1.f;
    const Loop slid = render(sl, none, p);
    int slides = 0;
    for (int i = 0; i + 1 < slid.count; ++i)
        if (slid.notes[(size_t) i].slide) { ++slides; CHECK(slid.notes[(size_t) i].start + slid.notes[(size_t) i].length > slid.notes[(size_t) i + 1].start); }
    CHECK(slides > 0);

    // tying one pitch joins the notes
    Settings root = s; root.movement = 0.f; root.slide = 1.f;
    CHECK(render(root, none, p).count == 1);

    // shift rotates the line
    Settings sh = s; sh.shift = 2;
    const Loop shifted = render(sh, none, p);
    CHECK(shifted.count == a.count);
    bool found = false;
    for (int i = 0; i < shifted.count; ++i) found |= shifted.notes[(size_t) i].step == 0 && shifted.notes[(size_t) i].start == 0.5;
    CHECK(found);

    // shuffle delays even steps only
    Settings sw = s; sw.shuffle = 75.f; sw.offGroove = 63;
    const Loop swung = render(sw, none, p);
    for (int i = 0; i < swung.count; ++i) {
        const double inStep = swung.notes[(size_t) i].start / 0.25;
        CHECK(std::abs(inStep - (int) inStep - (swung.notes[(size_t) i].step % 2 ? 0.5 : 0.0)) < 1e-6);
    }

    // hand edits survive generator changes, and round-trip through text
    Edits e;
    freezeRhythm(s, e);
    freezePitch(s, e);
    e.steps[1].on = true; e.steps[1].pitch = 7; e.steps[1].velocity = 120;
    Settings changed = randomised(s, 99);
    CHECK(changed.steps == s.steps && changed.root == s.root);
    const Steps kept = resolve(changed, e);
    CHECK(kept[1].on && kept[1].pitch == 7 && kept[1].velocity == 120);
    Edits back;
    CHECK(back.fromString(e.toString()));
    CHECK(back.toString() == e.toString());
    CHECK(! back.fromString("11;broken"));
    CHECK(back.manualRhythm);

    // chords
    const int cMaj[] = { 60, 64, 67 }, firstInv[] = { 64, 67, 72 }, aMin[] = { 57, 60, 64 }, single[] = { 50 };
    CHECK(findChord(cMaj, 3).rootPc == 0 && ! findChord(cMaj, 3).minor);
    CHECK(findChord(firstInv, 3).rootPc == 0);
    CHECK(findChord(aMin, 3).rootPc == 9 && findChord(aMin, 3).minor);
    CHECK(findChord(single, 1).rootNote == 50);
    CHECK(findChord(nullptr, 0).rootPc == -1);
    CHECK(placeRoot(9, 36) == 33 && placeRoot(5, 36) == 41);

    // every rate, length and random setting renders a legal loop
    for (uint32_t seed = 1; seed < 3000; ++seed) {
        Settings r = randomised(s, seed);
        r.steps = 16 + (int) (seed % 49); r.rate = (int) (seed % kNumRates);
        r.shuffle = 50.f + (float) (seed % 26); r.shift = (int) (seed % 65) - 32;
        Performance q; q.lengthAdjust = (float) (seed % 3) - 1.f; q.octave = (int) (seed % 7) - 3;
        checkLoop(render(r, none, q));
    }

    const auto mid = exportMidi(a, 2, 120.0, 1);
    CHECK(mid.size() > 30 && mid[0] == 'M' && mid[mid.size() - 3] == 0xFF);

    std::printf(failures ? "%d failures\n" : "all engine tests passed\n", failures);
    return failures ? 1 : 0;
}
