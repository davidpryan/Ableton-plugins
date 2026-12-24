// Engine tests (no JUCE).
#include "Engine/DiceEngine.h"
#include <cstdio>
#include <cstdlib>
#include <map>
#include <memory>
#include <vector>

using namespace dice;

static int failures = 0, checks = 0;
#define CHECK(x) do { ++checks; if (!(x)) { ++failures; std::printf("FAIL line %d: %s\n", __LINE__, #x); } } while (0)

struct Ev { long at; bool on; int note, vel, ch; bool rejected; };

struct Rig {
    std::unique_ptr<Engine> e = std::make_unique<Engine>();
    std::unique_ptr<EventList> out = std::make_unique<EventList>();
    Settings s; Routing r; Clock c { 1000.0, 0.002, false, 0.0 };   // 120 bpm at 1 kHz: a beat is 500 samples
    long time = 0;
    std::vector<Ev> log;
    std::vector<InEvent> pending;
    void key(int n, int v = 90, int off = 0) { pending.push_back({ InEvent::NoteOn, off, n, v, 1 }); }
    void up(int n, int off = 0) { pending.push_back({ InEvent::NoteOff, off, n, 0, 1 }); }
    void block(int n = 100) {
        out->clear();
        e->process(s, r, c, n, pending.data(), (int) pending.size(), *out);
        pending.clear();
        for (int i = 0; i < out->n; ++i) {
            const auto& o = out->e[(size_t) i];
            CHECK(o.offset >= 0 && o.offset < n);
            log.push_back({ time + o.offset, o.on, o.note, o.velocity, o.channel, o.kind == Event::Rejected });
        }
        time += n;
        if (c.playing) c.ppq += n * c.beatsPerSample;
    }
    void tap(int n, int hold = 50, int v = 90) { key(n, v); block(hold); up(n); block(200 - hold); }
    std::vector<Ev> ons() const { std::vector<Ev> v; for (auto& x : log) if (x.on) v.push_back(x); return v; }
    bool balanced() const {
        std::map<int, int> m;
        for (auto& x : log) { int& k = m[x.ch * 128 + x.note]; k += x.on ? 1 : -1; if (k < 0 || k > 1) return false; }
        for (auto& kv : m) if (kv.second != 0) return false;
        return true;
    }
};

static std::vector<int> pattern(Repeat mode, uint32_t seed, uint32_t freeSeed, bool playing) {
    Rig g; g.s.repeat = mode; g.s.seed = seed; g.e->seedFree(freeSeed);
    g.s.pitchChance = 1.f; g.s.pitchRange = 12; g.s.velChance = 1.f; g.c.playing = playing;
    for (int i = 0; i < 16; ++i) g.tap(60);
    std::vector<int> v; for (auto& x : g.ons()) { v.push_back(x.note); v.push_back(x.vel); }
    return v;
}

int main() {
    {   // defaults are transparent
        Rig g; g.key(60, 77, 10); g.block(); g.up(60, 30); g.block();
        CHECK(g.log.size() == 2);
        CHECK(g.log[0].at == 10 && g.log[0].on && g.log[0].note == 60 && g.log[0].vel == 77 && g.log[0].ch == 1);
        CHECK(g.log[1].at == 130 && !g.log[1].on);
    }
    {   // play chance: none, all, about half; rejected notes go to their own channel
        Rig g; g.s.playChance = 0.f; for (int i = 0; i < 20; ++i) g.tap(60); CHECK(g.log.empty());
        Rig h; h.s.playChance = 0.5f; for (int i = 0; i < 400; ++i) h.tap(60);
        CHECK(h.ons().size() > 150 && h.ons().size() < 250); CHECK(h.balanced());
        Rig j; j.s.playChance = 0.f; j.r.rejectChannel = 10; j.tap(62);
        CHECK(j.ons().size() == 1 && j.ons()[0].rejected && j.ons()[0].ch == 10); CHECK(j.balanced());
    }
    {   // chords pass or drop together
        Rig g; g.s.playChance = 0.5f;
        for (int i = 0; i < 100; ++i) {
            const size_t before = g.ons().size();
            g.key(60); g.key(64); g.key(67); g.block(); g.up(60); g.up(64); g.up(67); g.block();
            const size_t n = g.ons().size() - before; CHECK(n == 0 || n == 3);
        }
    }
    {   // pitch stays in the scale and in range
        Rig g; g.s.pitchChance = 1.f; g.s.pitchRange = 7; g.s.root = 2; g.s.scaleMask = 0x5AD;   // D minor
        for (int i = 0; i < 300; ++i) g.tap(62);
        for (auto& x : g.ons()) { const int d = (x.note - 2 + 120) % 12; CHECK((0x5AD >> d) & 1); CHECK(std::abs(x.note - 62) <= 7); }
        g.log.clear(); g.s.pitchMode = PitchMode::Between; g.s.pitchLow = 40; g.s.pitchHigh = 52;
        for (int i = 0; i < 100; ++i) g.tap(90);
        for (auto& x : g.ons()) CHECK(x.note >= 40 && x.note <= 52);
        g.log.clear(); g.s.pitchMode = PitchMode::SetTo; g.s.pitchNote = 61; g.tap(90);
        CHECK(g.ons()[0].note == 60 || g.ons()[0].note == 62);
        CHECK(snapToScale(61, 0, 0xAB5) == 60);
    }
    {   // octaves: whole octaves in the chosen direction, folded into range
        Rig g; g.s.octaveChance = 1.f; g.s.octaveRange = 2; g.s.octaveDir = OctaveDir::Up;
        for (int i = 0; i < 100; ++i) g.tap(60);
        for (auto& x : g.ons()) CHECK(x.note == 72 || x.note == 84);
        g.log.clear(); g.tap(125); CHECK(g.ons()[0].note <= 127 && g.ons()[0].note % 12 == 125 % 12);
    }
    {   // velocity modes
        Rig g; g.s.velChance = 1.f; g.s.velRange = 10;
        for (int i = 0; i < 100; ++i) g.tap(60, 50, 90);
        for (auto& x : g.ons()) CHECK(x.vel >= 80 && x.vel <= 100);
        g.log.clear(); g.s.velMode = VelMode::Between; g.s.velLow = 20; g.s.velHigh = 25; g.tap(60);
        CHECK(g.ons()[0].vel >= 20 && g.ons()[0].vel <= 25);
        g.log.clear(); g.s.velMode = VelMode::SetTo; g.s.velValue = 3; g.tap(60); CHECK(g.ons()[0].vel == 3);
    }
    {   // timing only delays, within the limit, and keeps the played length
        Rig g; g.s.timeChance = 1.f; g.s.timeMax = 80.0;
        for (int i = 0; i < 100; ++i) { const long t = g.time; g.log.clear(); g.tap(60, 50);
            CHECK(g.log.size() == 2); CHECK(g.log[0].at >= t && g.log[0].at < t + 80); CHECK(g.log[1].at - g.log[0].at == 50); }
    }
    {   // length modes
        Rig g; g.s.lenChance = 1.f; g.s.lenMode = LenMode::SetTo; g.s.lenA = 0.5;
        g.tap(60, 10); g.block(400); CHECK(g.log[1].at - g.log[0].at == 250);
        g.log.clear(); g.s.lenMode = LenMode::Between; g.s.lenA = 1.0; g.s.lenB = 0.5;
        for (int i = 0; i < 40; ++i) { g.log.clear(); g.tap(60, 10); g.block(600); const long l = g.log[1].at - g.log[0].at; CHECK(l >= 250 && l <= 500); }
        g.s.lenMode = LenMode::Stretch; g.s.lenA = 1.0; g.log.clear(); g.tap(60, 100); g.block(600);
        CHECK(g.log[1].at - g.log[0].at >= 100 && g.log[1].at - g.log[0].at <= 600);
        g.s.lenMode = LenMode::Shorten; g.s.lenA = 0.1;
        g.log.clear(); g.tap(60, 150); CHECK(g.log.size() == 2 && g.log[1].at - g.log[0].at == 50);
        g.log.clear(); g.tap(60, 20); CHECK(g.log.size() == 2 && g.log[1].at - g.log[0].at == 20);
    }
    {   // conditional steps count input notes and reset
        Rig g; g.s.condOn = true; g.s.condLength = 3; g.s.cond = { true, false, false };
        for (int i = 0; i < 9; ++i) g.tap(60);
        CHECK(g.ons().size() == 3);
        g.log.clear(); g.tap(60); g.c.playing = true; g.tap(60); CHECK(g.ons().size() == 2);
        g.log.clear(); g.s.condReset = CondReset::After1s; g.tap(60); g.block(1500); g.tap(60); CHECK(g.ons().size() >= 1);
        CHECK(g.e->conditionStep() == 0);
    }
    {   // repeatability
        CHECK(pattern(Repeat::NoteOrder, 7, 1, false) == pattern(Repeat::NoteOrder, 7, 999, false));
        CHECK(pattern(Repeat::SongPosition, 7, 1, true) == pattern(Repeat::SongPosition, 7, 999, true));
        CHECK(pattern(Repeat::NoteOrder, 7, 1, false) != pattern(Repeat::NoteOrder, 8, 1, false));
        CHECK(pattern(Repeat::Free, 7, 1, false) != pattern(Repeat::Free, 7, 999, false));
    }
    {   // a looped clip repeats in both seeded modes
        for (Repeat m : { Repeat::NoteOrder, Repeat::SongPosition }) {
            Rig g; g.s.repeat = m; g.s.pitchChance = 1.f; g.c.playing = true;
            for (int i = 0; i < 4; ++i) g.tap(60);
            g.c.ppq = 0.0;
            for (int i = 0; i < 4; ++i) g.tap(60);
            const auto v = g.ons(); CHECK(v.size() == 8);
            for (size_t i = 0; i < 4; ++i) CHECK(v[i].note == v[i + 4].note);
        }
    }
    {   // stress: everything random, never a stuck or doubled note
        Rig g; auto& s = g.s; g.r.rejectChannel = 2;
        s.playChance = 0.8f; s.pitchChance = s.octaveChance = s.velChance = s.timeChance = s.lenChance = 1.f;
        s.timeMax = 120; s.octaveRange = 1; s.pitchRange = 3; s.lenA = 0.1; s.lenB = 1.5;
        std::srand(5);
        for (int i = 0; i < 4000; ++i) {
            const int n = 60 + std::rand() % 6;
            if (std::rand() % 2) g.key(n, 90, std::rand() % 32); else g.up(n, std::rand() % 32);
            if (i % 500 == 0) s.lenMode = (LenMode) ((i / 500) % 4);
            g.block(32 + std::rand() % 200);
        }
        for (int n = 60; n < 66; ++n) for (int k = 0; k < 60; ++k) g.up(n);
        for (int i = 0; i < 20; ++i) g.block(500);
        CHECK(g.balanced()); CHECK(g.e->activeVoices() == 0);
    }
    {   // flush and all-notes-off silence everything
        Rig g; g.key(60); g.block(); g.out->clear(); g.e->flush(0, *g.out);
        CHECK(g.out->n == 1 && !g.out->e[0].on); CHECK(g.e->activeVoices() == 0);
        g.key(61); g.block(); g.pending.push_back({ InEvent::AllOff, 0, 0, 0, 1 }); g.block(); CHECK(g.e->activeVoices() == 0);
    }
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
