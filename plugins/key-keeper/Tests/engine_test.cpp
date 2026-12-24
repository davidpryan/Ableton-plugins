#include "Engine/KeyEngine.h"
#include <cstdio>
#include <cstdlib>
#include <initializer_list>
#include <memory>

using namespace kk;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

static bool is(const Voiced& v, std::initializer_list<int> want) {
    if (v.n != (int) want.size()) { std::printf("  got"); for (int i = 0; i < v.n; ++i) std::printf(" %d", v.note[(size_t) i]); std::printf("\n"); return false; }
    int i = 0;
    for (int w : want) if (v.note[(size_t) i++] != w) { std::printf("  got"); for (int k = 0; k < v.n; ++k) std::printf(" %d", v.note[(size_t) k]); std::printf("\n"); return false; }
    return true;
}

int main() {
    Settings s;                                          // C major
    CHECK(is(voice(60, s), { 60 }));
    CHECK(is(voice(61, s), { 60 }));                     // tie goes down
    s.correct = Correct::Up;    CHECK(is(voice(61, s), { 62 }));
    s.correct = Correct::Down;  CHECK(is(voice(66, s), { 65 }));
    s.correct = Correct::Block; CHECK(is(voice(61, s), {}));  CHECK(is(voice(62, s), { 62 }));
    s.correct = Correct::Nearest;

    s.chords = true;
    CHECK(is(voice(60, s), { 60, 64, 67 }));
    CHECK(is(voice(62, s), { 62, 65, 69 }));
    CHECK(is(voice(71, s), { 71, 74, 77 }));             // diminished on the seventh degree
    s.notes = 4;     CHECK(is(voice(67, s), { 67, 71, 74, 77 }));
    s.notes = 1;     CHECK(is(voice(60, s), { 60 }));
    s.notes = 3;
    s.inversion = 1; CHECK(is(voice(60, s), { 64, 67, 72 }));
    s.inversion = 2; CHECK(is(voice(60, s), { 67, 72, 76 }));
    s.inversion = 3; CHECK(is(voice(60, s), { 60, 64, 67 }));   // needs more notes than the chord has
    s.inversion = 0;
    s.voicing = Voicing::Open;  CHECK(is(voice(60, s), { 60, 67, 76 }));
    s.voicing = Voicing::Wide;  CHECK(is(voice(60, s), { 48, 67, 76 }));
    s.voicing = Voicing::Drop2; CHECK(is(voice(60, s), { 52, 60, 67 }));
    s.voicing = Voicing::Close;
    s.octUp = true;   CHECK(is(voice(60, s), { 60, 64, 67, 72 }));
    s.octDown = true; CHECK(is(voice(60, s), { 48, 60, 64, 67, 72 }));
    s.colour = true;  CHECK(is(voice(60, s), { 48, 60, 64, 67, 72, 74 }));
    s.octUp = s.octDown = s.colour = false;
    s.sus = true;     CHECK(is(voice(60, s), { 60, 65, 67 }));
    s.sus = false;
    s.reach = true;   CHECK(is(voice(60, s), { 60, 64, 67, 71 }));
    s.reach = false;
    s.alter = true;   CHECK(is(voice(60, s), { 60, 63, 67 }));  CHECK(is(voice(62, s), { 62, 66, 69 }));
    s.alter = false;
    s.key = 9; s.scale = 1;                              // A minor
    CHECK(is(voice(69, s), { 69, 72, 76 }));
    s.key = 0; s.scale = 12;                             // pentatonic stacks every other step
    CHECK(is(voice(60, s), { 60, 64, 69 }));
    s.scale = kCustom; s.custom = bits(0, 7);
    CHECK(is(voice(63, s), { 60, 67, 72 }));             // two-note scale still builds upward
    s.custom = 0;       CHECK(voice(64, s).n > 0);       // empty custom scale behaves as the root
    s.custom = 0xfff;   CHECK(is(voice(60, s), { 60, 63, 66 }));

    // Every scale, key and option stays in range, sorted, and in the scale unless altered.
    for (int sc = 0; sc < kNumScales; ++sc)
        for (int key = 0; key < 12; ++key)
            for (int note = 0; note < 128; ++note)
                for (int vg = 0; vg < 4; ++vg) {
                    Settings t; t.scale = sc; t.key = key; t.chords = true; t.notes = 6; t.inversion = note % 6;
                    t.voicing = (Voicing) vg; t.octUp = t.octDown = t.colour = true;
                    const auto v = voice(note, t);
                    bool good = v.n > 0;
                    for (int i = 0; i < v.n; ++i)
                        good = good && v.note[(size_t) i] < 128 && inScale(v.note[(size_t) i], t) && (i == 0 || v.note[(size_t) i] > v.note[(size_t) i - 1]);
                    if (!good) { CHECK(good); note = 128; break; }
                }

    // Router: shared notes, momentary changes, key switches, bypass.
    auto r = std::make_unique<Router>();
    auto out = std::make_unique<OutList>();
    Settings p; p.chords = true; p.addedLevel = 0.5f;
    std::array<uint64_t, 2> m {};
    auto sounding = [&](int n) { r->heldOutput(m); return (m[(size_t) (n / 64)] >> (n % 64)) & 1; };
    r->noteOn(p, 0, 1, 60, 100, *out);                   // C E G
    CHECK(out->n == 3 && out->e[0].velocity == 100 && out->e[1].velocity == 50);
    r->noteOn(p, 0, 1, 64, 100, *out);                   // E G B
    r->noteOff(p, 0, 1, 60, *out);
    CHECK(!sounding(60) && sounding(64) && sounding(67) && sounding(71));
    r->noteOff(p, 0, 1, 64, *out);
    CHECK(!sounding(64) && !sounding(67) && !sounding(71));

    out->clear();
    r->noteOn(p, 0, 1, 60, 100, *out);
    Settings q = p; q.alter = true;
    r->revoice(q, 0, *out);
    CHECK(sounding(63) && !sounding(64) && sounding(67));
    r->revoice(p, 0, *out);
    CHECK(!sounding(63) && sounding(64));
    p.keySwitches = true;
    r->noteOn(p, 0, 1, 26, 100, *out);                   // D0 holds Sus
    CHECK(sounding(65) && !sounding(64) && !sounding(26));
    r->noteOff(p, 0, 1, 26, *out);
    CHECK(sounding(64) && !sounding(65));
    p.key = 1;                                           // changing key mid-note must not hang anything
    r->noteOff(p, 0, 1, 60, *out);
    CHECK(!sounding(60) && !sounding(64) && !sounding(67));
    p.on = false;
    r->noteOn(p, 0, 3, 61, 90, *out);
    CHECK(sounding(61));
    p.on = true;
    r->noteOff(p, 0, 3, 61, *out);
    CHECK(!sounding(61));
    p.outChannel = 5; out->clear();
    r->noteOn(p, 0, 2, 61, 90, *out);
    CHECK(out->n > 0 && out->e[0].channel == 5);
    r->releaseAll(0, *out);
    r->heldOutput(m); CHECK(m[0] == 0 && m[1] == 0);

    // Random playing with random settings never leaves a note on.
    std::srand(7);
    r->reset();
    int balance[16][128] = {};
    Settings z; z.keySwitches = true;
    for (int i = 0; i < 20000; ++i) {
        out->clear();
        const int what = std::rand() % 10, ch = 1 + std::rand() % 2, note = 20 + std::rand() % 40;
        if (what < 4) r->noteOn(z, 0, ch, note, 1 + std::rand() % 127, *out);
        else if (what < 8) r->noteOff(z, 0, ch, note, *out);
        else if (what == 8) {
            z.chords = std::rand() % 2; z.notes = 1 + std::rand() % 6; z.key = std::rand() % 12; z.scale = std::rand() % kNumScales;
            z.on = std::rand() % 5 != 0; z.octUp = std::rand() % 2; z.outChannel = std::rand() % 3;
        } else { z.alter = std::rand() % 2; z.sus = std::rand() % 2; r->revoice(z, 0, *out); }
        for (int k = 0; k < out->n; ++k) balance[out->e[(size_t) k].channel - 1][out->e[(size_t) k].note] = out->e[(size_t) k].on ? 1 : 0;
    }
    out->clear();
    r->releaseAll(0, *out);
    for (int k = 0; k < out->n; ++k) balance[out->e[(size_t) k].channel - 1][out->e[(size_t) k].note] = out->e[(size_t) k].on ? 1 : 0;
    int stuck = 0;
    for (auto& ch : balance) for (int b : ch) stuck += b;
    CHECK(stuck == 0);

    std::printf("%s (%d failures)\n", failures ? "FAILED" : "all tests passed", failures);
    return failures ? 1 : 0;
}
