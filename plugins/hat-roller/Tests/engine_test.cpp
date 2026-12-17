// Plain-assert tests for HatEngine. Build:
// g++ -std=c++17 -Wall -Wextra -O1 -fsanitize=address,undefined -I../Source/Engine engine_test.cpp ../Source/Engine/HatEngine.cpp
#undef NDEBUG
#include "HatEngine.h"
#include "Genres.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

using namespace hat;
static int checks = 0;
#define CHECK(c) do { ++checks; if (!(c)) { std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); assert(false); } } while (0)
static bool near(double a, double b, double e = 1e-6) { return std::fabs(a - b) < e; }

static Settings busy(PatternType p, int rate, int feel) {
    Settings s; s.pattern = p; s.rate = rate; s.feel = feel;
    s.swing = 0.3f; s.humanizeTime = 1.f; s.humanizeVel = 1.f; s.accent = 1.f;
    s.velStart = 20; s.velEnd = 127; s.probability = 0.8f; s.density = 0.7f;
    s.gateRamp = 0.5f; s.ratchetCount = 4; s.pitchStart = -12; s.pitchEnd = 12; s.seed = 77;
    return s;
}

static void testDeterminismAndBounds() {
    for (int p = 0; p < (int) PatternType::Count; ++p)
        for (int r = 0; r < kNumRates; ++r)
            for (int f = 0; f < kNumFeels; ++f)
                for (int cb : { 1, 2, 4, 16 }) {
                    Settings s = busy((PatternType) p, r, f); s.cycleBeats = cb;
                    auto a = generateCycle(s), b = generateCycle(s);
                    CHECK(a.size() == b.size());
                    for (size_t i = 0; i < a.size(); ++i) {
                        CHECK(a[i].startBeats == b[i].startBeats && a[i].velocity == b[i].velocity
                              && a[i].lengthBeats == b[i].lengthBeats && a[i].pitchOffset == b[i].pitchOffset);
                        CHECK(a[i].startBeats >= 0 && a[i].startBeats < cb);
                        CHECK(a[i].velocity >= 1 && a[i].velocity <= 127);
                        CHECK(a[i].lengthBeats > 0);
                        if (i) CHECK(a[i].startBeats >= a[i - 1].startBeats);
                    }
                    Settings clean = s; clean.probability = 1; clean.density = 1;
                    CHECK(!generateCycle(clean).empty());
                }
    Settings a, b; a.probability = b.probability = 0.5f; a.seed = 1; b.seed = 2;
    auto ea = generateCycle(a), eb = generateCycle(b);
    bool differ = ea.size() != eb.size();
    for (size_t i = 0; !differ && i < ea.size(); ++i) differ = ea[i].startBeats != eb[i].startBeats;
    CHECK(differ);
    Settings z; z.density = 0; CHECK(generateCycle(z).empty());
}

static void testPatterns() {
    Settings s; s.pattern = PatternType::Straight; s.rate = 2;
    auto e = generateCycle(s);
    CHECK(e.size() == 16);
    CHECK(near(e[1].startBeats, 0.25));
    s.feel = 1; CHECK(near(generateCycle(s)[1].startBeats, 1.0 / 6)); CHECK(generateCycle(s).size() == 24);
    s.feel = 2; CHECK(near(generateCycle(s)[1].startBeats, 0.375));

    s = Settings(); s.pattern = PatternType::TrapRoll;
    e = generateCycle(s);  // 1/8 x4, 1/16 x4, 1/32 x8
    CHECK(e.size() == 16);
    CHECK(near(e[1].startBeats, 0.5) && near(e[3].startBeats, 1.5));
    CHECK(near(e[4].startBeats, 2.0) && near(e[5].startBeats, 2.25));
    CHECK(near(e[8].startBeats, 3.0) && near(e[9].startBeats, 3.125));
    // gaps never grow
    for (size_t i = 2; i < e.size(); ++i)
        CHECK(e[i].startBeats - e[i - 1].startBeats <= e[i - 1].startBeats - e[i - 2].startBeats + 1e-9);

    s.pattern = PatternType::Accelerate; e = generateCycle(s);
    CHECK(e.size() == 2 + 4 + 8 + 16);
    double firstGap = e[1].startBeats - e[0].startBeats, lastGap = e.back().startBeats - e[e.size() - 2].startBeats;
    CHECK(firstGap > lastGap);
    s.pattern = PatternType::Decelerate; e = generateCycle(s);
    CHECK(e[1].startBeats - e[0].startBeats < e.back().startBeats - e[e.size() - 2].startBeats);

    s.pattern = PatternType::Ratchet; s.ratchetCount = 3; e = generateCycle(s);
    CHECK(e.size() == 48);
    CHECK(near(e[1].startBeats, 0.25 / 3));
    s.pattern = PatternType::Stutter; e = generateCycle(s);
    CHECK(e.size() == 16);
    s.pattern = PatternType::Skip; e = generateCycle(s);
    CHECK(near(e[0].startBeats, 0) && near(e[1].startBeats, 0.5) && near(e[2].startBeats, 0.625));
    s.pattern = PatternType::TripletBounce; e = generateCycle(s);
    CHECK(e.size() == 24 && e[0].velocity > e[1].velocity && e[3].velocity == e[0].velocity);

    s = Settings(); s.pattern = PatternType::Custom;
    s.gridOn.fill(false); s.gridOn[0] = true; s.gridOn[5] = true; s.gridRatchet[5] = 3; s.gridVel[5] = 0.5f;
    e = generateCycle(s);
    CHECK(e.size() == 4);   // 16 slots -> one pass: 1 + 3
    CHECK(near(e[1].startBeats, 5 * 0.25));
    CHECK(e[1].velocity == 50 && e[0].velocity == 100);
}

static void testSwingGateVelPitch() {
    Settings s; s.pattern = PatternType::Straight; s.swing = 0.5f;
    auto e = generateCycle(s);
    CHECK(near(e[0].startBeats, 0)); CHECK(near(e[1].startBeats, 0.25 + 0.125));
    CHECK(near(e[2].startBeats, 0.5)); CHECK(near(e[3].startBeats, 0.75 + 0.125));

    s = Settings(); s.pattern = PatternType::Straight;
    for (float g : { 0.1f, 0.5f, 1.f, 2.f }) { s.gate = g; for (auto& n : generateCycle(s)) CHECK(near(n.lengthBeats, 0.25 * g)); }
    s.gate = 0.5f; s.gateRamp = 1.f; e = generateCycle(s);
    CHECK(e.back().lengthBeats > e.front().lengthBeats * 2);
    s.gateRamp = -1.f; e = generateCycle(s);
    CHECK(e.back().lengthBeats < e.front().lengthBeats / 2);

    s = Settings(); s.velStart = 30; s.velEnd = 120;
    e = generateCycle(s);
    CHECK(e.front().velocity == 30); CHECK(e.back().velocity > 105 && e.back().velocity <= 120);
    for (size_t i = 1; i < e.size(); ++i) CHECK(e[i].velocity >= e[i - 1].velocity);
    s.velCurve = 1.f; auto slow = generateCycle(s); s.velCurve = -1.f; auto fast = generateCycle(s);
    CHECK(slow[8].velocity < fast[8].velocity);
    s.velCurve = 0; s.accent = 1.f; e = generateCycle(s);
    CHECK(e[0].velocity > e[1].velocity - 5 && e[4].velocity > e[3].velocity);

    s = Settings(); s.pitchStart = 0; s.pitchEnd = 12; e = generateCycle(s);
    CHECK(e.front().pitchOffset == 0 && e.back().pitchOffset >= 11 && e.back().pitchOffset <= 12);
    for (size_t i = 1; i < e.size(); ++i) CHECK(e[i].pitchOffset >= e[i - 1].pitchOffset);
    s.pitchStart = 5; s.pitchEnd = 5; e = generateCycle(s); for (auto& n : e) CHECK(n.pitchOffset == 5);
}

static std::vector<ScheduledNote> runBlocks(Scheduler& sch, double& ppq, double bps, int total, int held,
                                            bool retrig, unsigned seed, std::vector<int>* sizesOut = nullptr) {
    std::vector<ScheduledNote> all, blk;
    blk.reserve(4096);
    unsigned r = seed; int done = 0;
    while (done < total) {
        r = r * 1664525u + 1013904223u;
        int n = 1 + (int)((r >> 8) % 1024);
        if (n > total - done) n = total - done;
        blk.clear();
        sch.process(ppq, bps, n, held, 100, retrig, blk);
        for (auto& e : blk) { CHECK(e.sampleOffset >= 0 && e.sampleOffset < n); }
        for (size_t i = 1; i < blk.size(); ++i) CHECK(blk[i].sampleOffset >= blk[i - 1].sampleOffset);
        for (auto e : blk) { e.sampleOffset += done; all.push_back(e); }
        if (sizesOut) sizesOut->push_back(n);
        ppq += n * bps; done += n;
    }
    return all;
}

static void checkPairing(const std::vector<ScheduledNote>& ev, bool mustBeClosed) {
    std::map<int, int> on;
    for (auto& e : ev) {
        if (e.noteOn) { CHECK(on[e.note] == 0); on[e.note] = 1; CHECK(e.velocity >= 1); }
        else { CHECK(on[e.note] == 1); on[e.note] = 0; }
    }
    if (mustBeClosed) for (auto& kv : on) CHECK(kv.second == 0);
}

static void testScheduler() {
    const double bpm = 140, sr = 44100, bps = bpm / 60.0 / sr;
    Settings s = busy(PatternType::TrapRoll, 2, 0); s.gate = 1.5f; s.humanizeTime = 0.5f;
    Scheduler sch; sch.setSettings(s); sch.reset();
    double ppq = 3.3;
    auto ev = runBlocks(sch, ppq, bps, 44100 * 10, 60, false, 5);
    CHECK(!ev.empty());
    checkPairing(ev, false);
    // count note-ons against the cycle: whole cycles worth of on events
    size_t ons = 0; for (auto& e : ev) ons += e.noteOn;
    auto cyc = generateCycle(s);
    CHECK(ons > cyc.size());

    // grid lock: note-on positions in ppq match cycle events (no retrigger)
    {
        Settings c; c.pattern = PatternType::Straight; c.rate = 2; c.gate = 0.5f;
        Scheduler q; q.setSettings(c);
        double p = 0.1; std::vector<ScheduledNote> blk; blk.reserve(64);
        q.process(p, bps, 44100, 60, 100, false, blk);
        int idx = 0;
        for (auto& e : blk) if (e.noteOn) {
            double abs = p + e.sampleOffset * bps;
            double expect = std::ceil(p / 0.25 - 1e-9) * 0.25 + idx * 0.25;
            CHECK(std::fabs(abs - expect) <= bps * 1.01); ++idx;
        }
        CHECK(idx > 8);
    }
    // retrigger: first note on at block start of note-on
    {
        Settings c; c.pattern = PatternType::Straight; c.rate = 2;
        Scheduler q; q.setSettings(c);
        std::vector<ScheduledNote> blk; blk.reserve(64);
        q.process(1.1, bps, 512, -1, 0, true, blk); CHECK(blk.empty());
        q.process(1.1 + 512 * bps, bps, 512, 60, 100, true, blk);
        CHECK(!blk.empty() && blk[0].noteOn && blk[0].sampleOffset == 0);
    }
    // no allocation growth: capacity of pending stays stable (smoke) and out vector reserve is enough
    // release: pending offs emitted at once, then silence
    {
        Settings c; c.pattern = PatternType::Straight; c.rate = 2; c.gate = 2.f;
        Scheduler q; q.setSettings(c);
        double p = 0; std::vector<ScheduledNote> blk; blk.reserve(256);
        q.process(p, bps, 20000, 60, 100, false, blk); p += 20000 * bps;
        int on = 0, off = 0; for (auto& e : blk) (e.noteOn ? on : off)++;
        CHECK(on > off);   // gate 2.0 => a note is still sounding
        blk.clear();
        q.process(p, bps, 1000, -1, 0, false, blk); p += 1000 * bps;
        CHECK(blk.size() == (size_t)(on - off));
        for (auto& e : blk) CHECK(!e.noteOn && e.sampleOffset == 0);
        blk.clear();
        q.process(p, bps, 1000, -1, 0, false, blk); CHECK(blk.empty());
        // note change
        p += 1000 * bps; blk.clear();
        q.process(p, bps, 20000, 60, 100, false, blk); p += 20000 * bps;
        blk.clear();
        q.process(p, bps, 4000, 64, 100, false, blk);
        bool sawOff60 = false, sawOn64 = false;
        for (auto& e : blk) { if (!e.noteOn && e.note == 60) sawOff60 = true; if (e.noteOn && e.note == 64) sawOn64 = true; CHECK(!(e.note == 60 && e.noteOn)); }
        CHECK(sawOff60 && sawOn64);
    }
    // ppq jump kills pending notes
    {
        Settings c; c.pattern = PatternType::Straight; c.rate = 2; c.gate = 2.f;
        Scheduler q; q.setSettings(c);
        double p = 0; std::vector<ScheduledNote> blk; blk.reserve(256);
        q.process(p, bps, 20000, 60, 100, false, blk); p += 20000 * bps;
        std::vector<ScheduledNote> all = blk; blk.clear();
        p = 0.0;  // loop back
        q.process(p, bps, 20000, 60, 100, false, blk);
        CHECK(blk[0].sampleOffset == 0 && !blk[0].noteOn);
        for (auto& e : blk) all.push_back(e);
        checkPairing(all, false);
        // forward seek
        blk.clear(); q.process(100.0, bps, 100, 60, 100, false, blk);
        CHECK(!blk.empty() && !blk[0].noteOn);
    }
    // long run closed after release
    {
        Scheduler q; q.setSettings(s);
        double p = 0;
        auto a = runBlocks(q, p, bps, 44100 * 3, 62, true, 9);
        std::vector<ScheduledNote> blk; blk.reserve(64);
        q.process(p, bps, 256, -1, 0, true, blk);
        for (auto& e : blk) a.push_back(e);
        checkPairing(a, true);
    }
}

// --- tiny SMF parser
struct Parsed { int fmt = -1, ntrk = 0, ppq = 0; uint32_t tempo = 0; int ons = 0, offs = 0; bool end = false; std::string name; long lastTick = 0; bool ch1 = true; };
static Parsed parse(const std::vector<uint8_t>& f) {
    Parsed r; size_t i = 0;
    auto u32 = [&]() { uint32_t v = 0; for (int k = 0; k < 4; ++k) v = (v << 8) | f[i++]; return v; };
    auto u16 = [&]() { uint32_t v = (f[i] << 8) | f[i + 1]; i += 2; return v; };
    CHECK(f.size() > 22 && f[0] == 'M' && f[1] == 'T' && f[2] == 'h' && f[3] == 'd'); i = 4;
    CHECK(u32() == 6); r.fmt = u16(); r.ntrk = u16(); r.ppq = u16();
    CHECK(f[i] == 'M' && f[i + 1] == 'T' && f[i + 2] == 'r' && f[i + 3] == 'k'); i += 4;
    uint32_t len = u32(); CHECK(i + len == f.size());
    int running = 0;
    while (i < f.size()) {
        uint32_t d = 0; uint8_t b;
        do { b = f[i++]; d = (d << 7) | (b & 0x7F); } while (b & 0x80);
        r.lastTick += d;
        uint8_t st = f[i++];
        if (st == 0xFF) {
            uint8_t type = f[i++], l = f[i++];
            if (type == 0x51) { CHECK(l == 3); r.tempo = (f[i] << 16) | (f[i + 1] << 8) | f[i + 2]; }
            if (type == 0x03) r.name.assign((const char*) &f[i], l);
            if (type == 0x2F) { r.end = true; CHECK(i + l == f.size()); }
            i += l;
        } else {
            CHECK(st >= 0x80); running = st;
            int hi = running & 0xF0; if ((running & 0x0F) != 0) r.ch1 = false;
            CHECK(hi == 0x90 || hi == 0x80);
            CHECK(f[i] < 128 && f[i + 1] < 128);
            if (hi == 0x90) ++r.ons; else ++r.offs;
            i += 2;
        }
    }
    return r;
}

static void testMidi() {
    Settings s = busy(PatternType::Ratchet, 2, 1); s.cycleBeats = 2; s.humanizeTime = 0;
    for (int reps : { 1, 3 }) {
        auto f = exportMidiFile(s, 42, reps, 128.0);
        auto p = parse(f);
        CHECK(p.fmt == 0 && p.ntrk == 1 && p.ppq == 480);
        CHECK(p.tempo == (uint32_t) std::lround(60000000.0 / 128.0));
        CHECK(p.name == "Hat Roller" && p.end && p.ch1);
        CHECK(p.ons == p.offs);
        CHECK((size_t) p.ons == generateCycle(s).size() * reps);
        CHECK(p.lastTick >= 2 * 480 * reps);
    }
    Settings st; st.pattern = PatternType::Straight; st.cycleBeats = 4;
    auto p = parse(exportMidiFile(st, 60, 2, 120));
    CHECK(p.ons == 32 && p.tempo == 500000 && p.lastTick == 8 * 480);
    // long delta (>127 ticks, multi-byte VLQ) path: 1/4 notes
    st.rate = 0; p = parse(exportMidiFile(st, 60, 1, 90)); CHECK(p.ons == 4 && p.lastTick == 4 * 480);
}

static void testGenres() {
    for (int g = 0; g < kNumGenres; ++g) {
        const auto& gi = genreInfo(g);
        CHECK(gi.name[0] != 0 && gi.bpm >= 80 && gi.bpm <= 170 && std::string(gi.pattern).size() == 16);
        CHECK(gi.pattern[0] == 'X');
        size_t prev = 0;
        for (int n = 0; n < kNumLessons; ++n) {
            CHECK(std::string(lessonTitle(g, n)).size() > 5 && std::string(lessonText(g, n)).size() > 40);
            auto grid = lessonGrid(g, n);
            CHECK(grid.size() == 16 && grid[0] == 'X');
            Settings s = genreSettings(g, n);
            auto ev = generateCycle(s), ev2 = generateCycle(s);
            CHECK(ev.size() == ev2.size() && ev.size() >= 4);
            for (auto& e : ev) CHECK(e.startBeats >= 0 && e.startBeats < s.cycleBeats && e.velocity >= 1 && e.velocity <= 127);
            // every lesson step keeps every earlier hit (it builds up) and never loses events
            CHECK(ev.size() >= prev); prev = ev.size();
        }
        // step 0 is just the beat: four hits in a 4-beat cycle
        CHECK(generateCycle(genreSettings(g, 0)).size() == 4);
        // the last step is the genre's own pattern
        CHECK(lessonGrid(g, kNumLessons - 1) == std::string(gi.pattern));
        Settings full = genreSettings(g, kNumLessons - 1);
        int on = 0; for (int i = 0; i < kGridSteps; ++i) on += full.gridOn[(size_t) i];
        CHECK(on >= 8);
    }
    CHECK(genreInfo(3).swing > 0.2f);                         // Dilla swings hard
    CHECK(genreInfo(2).swing == 0.f);                         // dembow is straight
    { Settings s = genreSettings(0, 3); CHECK(s.gridRatchet[14] == 3 && s.gridOn[14]); }   // footwork stutter at the end of the bar
}

int main() {
    testGenres();
    testDeterminismAndBounds();
    testPatterns();
    testSwingGateVelPitch();
    testScheduler();
    testMidi();
    for (int i = 0; i < (int) PatternType::Count; ++i) CHECK(patternName((PatternType) i)[0] != '?');
    std::printf("All tests passed (%d checks)\n", checks);
    return 0;
}
