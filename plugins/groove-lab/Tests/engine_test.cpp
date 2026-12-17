// JUCE-free tests for the Groove Lab engine.
#include "Engine/GrooveEngine.h"
#include <cmath>
#include <cstdio>
#include <set>
#include <string>

static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)

using namespace gl;

static SeqSettings defaultSeq() {
    SeqSettings S;
    for (int l = 0; l < kLanes; ++l) S.lane[(size_t) l].note = defaultLaneNote(l);
    return S;
}

static int totalHits(const Pattern& p) { int n = 0; for (int l = 0; l < kLanes; ++l) n += countHits(p, l); return n; }

int main() {
    // templates are all 16 steps and every style has a kick on the one
    for (int s = 0; s < kNumStyles; ++s)
        for (int l = 0; l < kLanes; ++l) {
            float sum = 0; for (int i = 0; i < 16; ++i) sum += templateWeight(s, l, i);
            CHECK(sum > 0.5f);
            CHECK(templateWeight(s, 0, 0) == 1.f);
        }

    // beat school: every genre has a kick on the one, lessons build lane by lane and end full
    for (int g = 1; g <= kNumGenres; ++g) {
        CHECK(genreWeight(g, 0, 0) == 1.f);
        for (int l = 0; l < kLanes; ++l) { float sum = 0; for (int i = 0; i < 16; ++i) sum += genreWeight(g, l, i); CHECK(sum > 0.5f); }
        CHECK(lessonLaneMask(g, 0) == 0x01u);
        CHECK(lessonLaneMask(g, kNumLessons - 1) == 0xFFu);
        for (int n = 1; n < kNumLessons; ++n) CHECK((lessonLaneMask(g, n) & lessonLaneMask(g, n - 1)) == lessonLaneMask(g, n - 1));
        for (int n = 0; n < kNumLessons; ++n) CHECK(std::string(lessonTitle(g, n)).size() > 5 && std::string(lessonText(g, n)).size() > 40);
        const auto& su = genreSetup(g);
        CHECK(su.bpm >= 80 && su.bpm <= 170 && su.swing >= 0.f && su.swing <= 0.75f);
        // lane mask: only masked lanes get hits, and the result is deterministic
        Pattern a, b; GenOptions o; o.genre = g; o.seed = 7; o.density = 0.9f;
        o.laneMask = lessonLaneMask(g, 0); generate(a, o); generate(b, o);
        CHECK(encodeBank(Bank { a, b }) == encodeBank(Bank { b, a }));
        for (int l = 1; l < kLanes; ++l) CHECK(countHits(a, l) == 0);
        CHECK(countHits(a, 0) >= 2);
        o.laneMask = 0xFF; generate(a, o);
        int total = 0; for (int l = 0; l < kLanes; ++l) total += countHits(a, l);
        CHECK(total > 12);
    }
    // dembow snare figure is the 3-3-2 shape (steps 3, 6, 11, 14)
    CHECK(genreWeight(3, 1, 3) == 1.f && genreWeight(3, 1, 6) == 1.f && genreWeight(3, 1, 11) == 1.f && genreWeight(3, 1, 14) == 1.f);
    // Dilla pushes the snare late and the kick early; footwork kick has the 3-3-3-3-2-2 grouping
    CHECK(genreSetup(4).shift[1] > 0.f && genreSetup(4).shift[0] < 0.f);
    CHECK(genreWeight(1, 0, 3) == 1.f && genreWeight(1, 0, 6) == 1.f && genreWeight(1, 0, 9) == 1.f && genreWeight(1, 0, 12) == 1.f && genreWeight(1, 0, 14) == 1.f);

    // encode/decode round trip
    {
        Bank b; GenOptions o; o.seed = 5; generate(b.p[0], o); o.seed = 6; o.style = 2; generate(b.p[1], o);
        b.p[1].s[3][4].ratchet = 3; b.p[1].s[3][4].prob = 42;
        Bank c; auto str = encodeBank(b);
        CHECK(decodeBank(str, c));
        CHECK(encodeBank(c) == str);
        CHECK(!decodeBank("junk", c));
        str[10] = 'z'; CHECK(!decodeBank(str, c));
    }

    // generation is deterministic, density increases hit count, steps are respected, locks are kept
    {
        Pattern a, b; GenOptions o; o.seed = 42; o.steps = 16;
        generate(a, o); generate(b, o);
        CHECK(encodeBank(Bank { a, b }) == encodeBank(Bank { b, a }));
        for (int s = 0; s < kNumStyles; ++s) {
            o.style = s; o.variation = 0.2f; int lo = 0, hi = 0;
            for (uint32_t seed = 1; seed <= 8; ++seed) {
                o.seed = seed; o.density = 0.1f; generate(a, o); lo += totalHits(a);
                o.density = 0.95f; generate(a, o); hi += totalHits(a);
                CHECK(a.s[0][0].vel > 0);
            }
            CHECK(hi > lo);
        }
        o.steps = 8; o.style = 1; generate(a, o);
        for (int l = 0; l < kLanes; ++l) for (int i = 8; i < kMaxSteps; ++i) CHECK(a.s[(size_t) l][(size_t) i].vel == 0);
        o.steps = 16; generate(a, o);
        const Step kick5 = a.s[1][4];
        o.lockMask = 1u << 1; o.seed = 999; generate(a, o);
        CHECK(a.s[1][4].vel == kick5.vel);
        // probabilistic mode writes probabilities below 100
        o.lockMask = 0; o.probabilistic = true; o.density = 0.5f; generate(a, o);
        bool anyLow = false; for (auto& l : a.s) for (auto& s : l) anyLow |= (s.vel > 0 && s.prob < 100);
        CHECK(anyLow);
    }

    // randomize modes
    {
        Pattern p; GenOptions o; o.density = 0.5f; o.steps = 16;
        for (int m = 0; m < kNumRandModes; ++m) { randomizeLane(p, 3, m, o, 7); CHECK(countHits(p, 3) >= 0); }
        randomizeLane(p, 2, 3, o, 1);   // euclid
        CHECK(countHits(p, 2) == (int) std::lround(1 + 0.5 * 16 * 0.5));
        clearPattern(p, 1u << 2); CHECK(countHits(p, 2) > 0); CHECK(countHits(p, 3) == 0);
    }

    // swing warp: monotonic, fixed at pair boundaries, delays the off grid slot
    {
        double prev = -1; for (double t = 0; t < 4; t += 0.01) { double w = swingWarp(t, 0.25, 0.5); CHECK(w >= prev); prev = w; }
        CHECK(std::fabs(swingWarp(0.5, 0.25, 0.6) - 0.5) < 1e-9);
        CHECK(std::fabs(swingWarp(0.25, 0.25, 0.5) - 0.375) < 1e-9);
        CHECK(std::fabs(swingWarp(1.0, 0.25, 0.0) - 1.0) < 1e-12);
    }

    // collectEvents: splitting a range into blocks yields exactly the same events
    {
        Bank bank; GenOptions o; o.seed = 3; o.probabilistic = true; o.variation = 0.6f; generate(bank.p[0], o);
        bank.p[0].s[3][2].ratchet = 3;
        SeqSettings S = defaultSeq(); S.swing = 0.4f; S.lane[2].shift = -0.3f; S.lane[3].chainSrc = 1; S.lane[3].chainProb = 0.7f;
        S.lane[6].len = 12; S.lane[6].rotate = 2; S.seed = 11;
        std::vector<NoteEvt> whole, parts;
        collectEvents(bank, S, 0.0, 16.0, whole);
        double t = 0; int i = 0;
        while (t < 16.0) { double e = std::min(16.0, t + 0.37 + 0.11 * (i++ % 5)); collectEvents(bank, S, t, e, parts); t = e; }
        CHECK(whole.size() == parts.size());
        auto key = [](const NoteEvt& e) { return std::to_string((long) std::lround(e.beat * 1e6)) + ":" + std::to_string(e.lane) + ":" + std::to_string(e.vel); };
        std::multiset<std::string> a, b; for (auto& e : whole) a.insert(key(e)); for (auto& e : parts) b.insert(key(e));
        CHECK(a == b);
        CHECK(!whole.empty());
        // mute / solo
        S.lane[0].mute = true; whole.clear(); collectEvents(bank, S, 0, 8, whole);
        for (auto& e : whole) CHECK(e.lane != 0);
        S.lane[0].mute = false; S.lane[1].solo = true; whole.clear(); collectEvents(bank, S, 0, 8, whole);
        for (auto& e : whole) CHECK(e.lane == 1 || (e.lane == 3 && false));
    }

    // chain: lane 3 empty, chained from kick, always follows kick
    {
        Bank bank; bank.p[0].s[0][0] = { 100, 100, 1 }; bank.p[0].s[0][8] = { 100, 100, 1 };
        SeqSettings S = defaultSeq(); S.lane[3].chainSrc = 1; S.lane[3].chainProb = 1.f; S.lane[3].note = 42;
        std::vector<NoteEvt> ev; collectEvents(bank, S, 0, 4, ev);
        int kicks = 0, hats = 0; for (auto& e : ev) { kicks += e.lane == 0; hats += e.lane == 3; }
        CHECK(kicks == 2 && hats == 2);
    }

    // morph endpoints
    {
        Bank bank; bank.p[0].s[0][0] = { 90, 100, 1 }; bank.p[1].s[0][1] = { 80, 100, 1 };
        SeqSettings S = defaultSeq(); S.morph = 0.f; CHECK(effectiveStep(bank, S, 0, 0).vel == 90 && effectiveStep(bank, S, 0, 1).vel == 0);
        S.morph = 1.f; CHECK(effectiveStep(bank, S, 0, 0).vel == 0 && effectiveStep(bank, S, 0, 1).vel == 80);
    }

    // probability: ~50% of passes trigger; fixed mode is identical every pass
    {
        Bank bank; bank.p[0].s[0][0] = { 100, 50, 1 };
        SeqSettings S = defaultSeq(); S.seed = 5; S.lane[0].len = 4; S.stepBeats = 0.25;
        std::vector<NoteEvt> ev; collectEvents(bank, S, 0, 1000, ev);   // 1000 beats = 1000 passes of 1 beat
        CHECK(ev.size() > 380 && ev.size() < 620);
        S.reroll = false; ev.clear(); collectEvents(bank, S, 0, 1000, ev);
        CHECK(ev.size() == 0 || ev.size() == 1000);
    }

    // humanizer
    {
        HumSettings h; h.latencyMs = 20; h.spreadMs = 10; h.seed = 9;
        for (uint32_t c = 0; c < 500; ++c) {
            auto r = humanize(h, 120, 1.0 + c * 0.013, 100, c);
            CHECK(r.delayBeats >= 0.0);
            CHECK(r.delayBeats <= (0.020 + 0.010) * 2.0 + 1e-9);   // 120 bpm = 2 beats/s
            CHECK(r.vel >= 1 && r.vel <= 127);
        }
        // swing delays an off-grid-slot hit, never an on-slot one (no spread/quantize)
        h = HumSettings {}; h.swing = 0.5f; h.latencyMs = 0;
        CHECK(std::fabs(humanize(h, 120, 0.25, 100, 1).delayBeats - 0.125) < 1e-9);
        CHECK(std::fabs(humanize(h, 120, 0.5, 100, 1).delayBeats) < 1e-9);
        // quantize pulls a late note back within the latency window, and an early one forward
        h = HumSettings {}; h.quantize = 1.f; h.latencyMs = 100;
        auto r = humanize(h, 120, 0.27, 100, 1);   // 0.02 late of grid slot 0.25 -> can go 0.02 earlier
        CHECK(std::fabs(r.delayBeats - (0.2 - 0.02)) < 1e-9);
        r = humanize(h, 120, 0.23, 100, 1);
        CHECK(std::fabs(r.delayBeats - (0.2 + 0.02)) < 1e-9);
        // ghost notes
        h = HumSettings {}; h.ghostChance = 1.f; h.ghostVel = 0.5f; h.ghostOffsetBeats = 0.25;
        r = humanize(h, 120, 0.0, 100, 1);
        CHECK(r.ghost && r.ghostVel == 50 && r.ghostDelayBeats > r.delayBeats);
        h.ghostChance = 0.f; CHECK(!humanize(h, 120, 0.0, 100, 1).ghost);
    }

    // MIDI export
    {
        Bank bank; GenOptions o; generate(bank.p[0], o);
        auto f = exportMidiFile(bank, defaultSeq(), 2, 128.0);
        CHECK(f.size() > 40 && f[0] == 'M' && f[1] == 'T' && f[2] == 'h' && f[3] == 'd');
        CHECK(f[f.size() - 3] == 0xFF && f[f.size() - 2] == 0x2F && f[f.size() - 1] == 0x00);
    }

    if (failures) { std::printf("%d check(s) failed\n", failures); return 1; }
    std::printf("all engine tests passed\n");
    return 0;
}
