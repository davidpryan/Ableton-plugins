#include "../Source/Engine/Player.h"
#include "../Source/Presets.h"
#include <cmath>
#include <cstdio>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

using namespace pp;
static int failures = 0;
#define CHECK(c) do { if (!(c)) { std::printf("FAIL line %d: %s\n", __LINE__, #c); ++failures; } } while (0)

struct Ev { bool on; double beat; int note, vel, ch; };
constexpr double kBps = 120.0 / 60.0 / 48000.0;

static std::vector<Ev> run(Player& pl, const Bank& bank, const Globals& g, double start, double beats, int block, bool running = true) {
    std::vector<Ev> out;
    auto ev = std::make_unique<EventList>();
    const long total = std::lround(beats / kBps);
    for (long done = 0; done < total; done += block) {
        const int n = (int) std::min<long>(block, total - done);
        const double ppq = start + done * kBps;
        ev->clear();
        pl.sequence(bank, g, ppq, kBps, 0, n, running, *ev);
        pl.endBlock(n, *ev);
        for (int i = 0; i < ev->n; ++i) {
            const auto& e = ev->e[(size_t) i];
            CHECK(e.offset >= 0 && e.offset < n);
            out.push_back({ e.on, ppq + e.offset * kBps, e.note, e.vel, e.channel });
        }
    }
    return out;
}
// Every note-on gets exactly one note-off and nothing is left sounding.
static bool balanced(const std::vector<Ev>& v) {
    std::map<std::pair<int, int>, int> n;
    for (const auto& e : v) {
        n[{ e.ch, e.note }] += e.on ? 1 : -1;
        if (n[{ e.ch, e.note }] < 0 || n[{ e.ch, e.note }] > 1) return false;
    }
    for (const auto& kv : n) if (kv.second != 0) return false;
    return true;
}
static int ons(const std::vector<Ev>& v) { int n = 0; for (auto& e : v) n += e.on; return n; }

int main() {
    // every chord symbol in every set parses, and every set but Empty fills 16 pads in all keys
    for (int s = 0; s < (int) chordSets().size(); ++s) {
        std::istringstream in(chordSets()[(size_t) s].chords);
        std::string tok;
        int n = 0;
        while (in >> tok) { Symbol sym; const bool ok = parseSymbol(tok, sym); if (!ok) std::printf("bad symbol %s in %s\n", tok.c_str(), chordSets()[(size_t) s].name); CHECK(ok); ++n; }
        CHECK(n == (s == emptySetIndex() ? 0 : kPads));
        for (int root = 0; root < 12; ++root)
            for (const auto& c : buildSet(s, root)) CHECK(s == emptySetIndex() ? c.empty() : c.n >= 2);
    }
    {   // naming
        Symbol sym;
        auto name = [&](const char* t, int key) { parseSymbol(t, sym); return chordName(buildChord(sym, key, Close), false); };
        CHECK(name("I", 0) == "C");
        CHECK(name("vi7", 0) == "Am7");
        CHECK(name("V7sus4", 0) == "G7sus4");
        CHECK(name("Imaj9", 0) == "Cmaj9");
        CHECK(name("V/3", 0) == "G/B");
        CHECK(name("iih", 0) == "Dm7b5");
        CHECK(noteName(60, false) == "C3");
        parseSymbol("bVII", sym);
        CHECK(numeral(buildChord(sym, 0, Close), 0) == "bVII");
    }
    {   // suggestions: from V the tonic is a strong move; from nothing there are none
        const auto pads = buildSet(0, 0);
        const auto s = suggest(pads, 1, 0, false);
        CHECK(s[0] == 3);
        CHECK(s[1] == -1);
        for (int v : suggest(buildSet(emptySetIndex(), 0), 0, 0, false)) CHECK(v == -1);
    }
    {   // timeline editing
        Pattern p;
        addEvent(p, 0, 32, 0);
        addEvent(p, 8, 8, 1);                               // split in three
        CHECK(p.numEvents == 3 && p.ev[0].len == 8 && p.ev[1].pad == 1 && p.ev[2].start == 16 && p.ev[2].len == 16);
        addEvent(p, 4, 24, 2);
        CHECK(p.numEvents == 3 && p.ev[0].len == 4 && p.ev[1].len == 24 && p.ev[2].start == 28);
        CHECK(eventAt(p, 5) == 1 && eventAt(p, 40) == -1);
        copyBars(p, 0, 4, 4);
        CHECK(p.numEvents == 6 && p.ev[3].start == 64);
    }
    {   // state round trip
        const auto& f = factoryPresets()[1];
        Pattern q;
        CHECK(decode(q, encode(f.bank[0])));
        CHECK(encode(q) == encode(f.bank[0]));
        CHECK(!decode(q, { 1, 2, 3 }));
    }
    {   // voicing controls
        Pattern p;
        loadSet(p, 0, 0);
        const Chord plain = voiceChord(p, 0, {}, 0);
        CHECK(plain.n == 4 && plain.note[0] == 36);
        p.s.bassMode = 1;
        CHECK(voiceChord(p, 0, {}, 0).n == 3);
        p.s.inversion = 1;
        CHECK(voiceChord(p, 0, {}, 0).note[0] == plain.note[2]);
        p.s.inversion = 0; p.s.bassMode = 0; p.s.addRoot = 3;
        CHECK(voiceChord(p, 0, {}, 0).n == 6);
        p.s.addRoot = 0; p.s.rangeLo = 60; p.s.rangeHi = 72;
        const Chord r = voiceChord(p, 0, {}, 0);
        for (int i = 0; i < r.n; ++i) CHECK(r.note[(size_t) i] >= 60 && r.note[(size_t) i] <= 72);
        CHECK(voiceChord(p, 0, {}, 1).note[0] == r.note[0] + 12);
        p.s = {};
        p.s.lead = 1;
        const Chord from = voiceChord(p, 0, {}, 0);
        const Chord led = voiceChord(p, 1, from, 0);       // C -> G keeps G near where it was
        CHECK(led.has(55 + 12) || led.has(55));
        for (int i = 1; i < led.n; ++i) CHECK(std::abs((int) led.note[(size_t) i] - (int) from.note[(size_t) i]) <= 5);
    }
    {   // changing key and back again does not drift
        Pattern p;
        loadSet(p, 0, 0);
        const auto before = encode(p);
        for (int k : { 7, 2, 9, 4, 0 }) changeRoot(p, k);
        CHECK(encode(p) == before);
    }
    // the timeline: timing, note pairing, loop, block-size independence
    Bank bank {};
    for (auto& p : bank) loadSet(p, 0, 0);
    bank[0].s.bars = 2;
    addEvent(bank[0], 0, 16, 0);
    addEvent(bank[0], 16, 16, 1);
    Globals g;
    for (int block : { 1, 37, 512, 4096 }) {
        Player pl; pl.prepare(48000.0);
        auto v = run(pl, bank, g, 0.0, 16.0, block);
        auto tail = run(pl, bank, g, 16.0, 0.5, block, false);
        v.insert(v.end(), tail.begin(), tail.end());
        CHECK(balanced(v));
        CHECK(ons(v) == 4 * 4);
        std::vector<double> starts;
        for (const auto& e : v) if (e.on && (starts.empty() || std::abs(e.beat - starts.back()) > 0.01)) starts.push_back(e.beat);
        CHECK(starts.size() == 4);
        for (size_t i = 0; i < starts.size(); ++i) CHECK(std::abs(starts[i] - 4.0 * (double) i) < 1.0e-3);
    }
    {   // starting in the middle of a chord chases it
        Player pl; pl.prepare(48000.0);
        CHECK(ons(run(pl, bank, g, 2.0, 0.5, 256)) == 4);
        CHECK(pl.sequencePad() == 0);
    }
    {   // shuffle delays odd sixteenths only
        Bank b = bank;
        b[0].numEvents = 0;
        b[0].s.shuffle = 75;
        addEvent(b[0], 1, 1, 0);
        Player pl; pl.prepare(48000.0);
        const auto v = run(pl, b, g, 0.0, 2.0, 128);
        CHECK(!v.empty() && std::abs(v.front().beat - 0.375) < 1.0e-3);
        CHECK(balanced(v));
    }
    {   // pattern changes wait for the bar line
        Bank b = bank;
        b[1].s.bars = 1;
        addEvent(b[1], 0, 16, 3);
        Player pl; pl.prepare(48000.0);
        run(pl, b, g, 0.0, 1.0, 256);
        Globals g2 = g; g2.pattern = 1;
        auto v = run(pl, b, g2, 1.0, 2.0, 256);
        CHECK(v.empty() && pl.playingPattern() == 0);
        run(pl, b, g2, 3.0, 1.5, 256);
        CHECK(pl.playingPattern() == 1 && pl.sequencePad() == 3);
    }
    {   // hand-played pads take over, share notes cleanly, and everything is released
        Player pl; pl.prepare(48000.0);
        auto ev = std::make_unique<EventList>();
        std::vector<Ev> v = run(pl, bank, g, 0.0, 1.0, 256);
        auto take = [&] { for (int i = 0; i < ev->n; ++i) v.push_back({ ev->e[(size_t) i].on, 0, ev->e[(size_t) i].note, ev->e[(size_t) i].vel, ev->e[(size_t) i].channel }); ev->clear(); };
        Globals gr = g; gr.rootOut = true;
        pl.liveOn(bank, gr, 0, 0, 0, *ev); take();
        CHECK(v.back().ch == 2 && v.back().note == 36);
        pl.liveOn(bank, gr, 1, 0, 0, *ev); take();
        pl.liveOff(0, *ev); take();
        pl.allOff(0, *ev); take();
        CHECK(balanced(v));
    }
    {   // humanised timing and velocity still pair up, even when stopped at once
        Bank b = bank;
        b[0].s.humanTime = 100; b[0].s.humanVel = 100;
        Player pl; pl.prepare(48000.0);
        auto v = run(pl, b, g, 0.0, 12.0, 64);
        auto tail = run(pl, b, g, 12.0, 0.5, 64, false);
        v.insert(v.end(), tail.begin(), tail.end());
        CHECK(balanced(v));
        CHECK(ons(v) == 12);
        run(pl, b, g, 0.0, 0.001, 16);
        auto stop = run(pl, b, g, 0.0, 0.5, 64, false);
        CHECK(balanced(stop) || stop.size() <= 4);
    }
    for (const auto& f : factoryPresets()) {
        Player pl; pl.prepare(48000.0);
        const double beats = f.bank[0].s.bars * 4.0;
        auto v = run(pl, f.bank, g, 0.0, beats, 480);
        auto tail = run(pl, f.bank, g, beats, 0.5, 480, false);
        v.insert(v.end(), tail.begin(), tail.end());
        const bool blank = std::string(f.name) == "Blank Page";
        CHECK(blank ? v.empty() : ons(v) > 0);
        CHECK(balanced(v));
    }
    std::printf("%s (%d failures)\n", failures == 0 ? "OK" : "FAILED", failures);
    return failures == 0 ? 0 : 1;
}
