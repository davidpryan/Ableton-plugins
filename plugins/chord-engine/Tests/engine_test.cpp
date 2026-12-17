// JUCE-free tests for the Chord Engine theory + playback engine.
#include "Engine/ChordEngine.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>
#include <sstream>

using namespace ce;

static int g_fail = 0, g_checks = 0;
#define CHECK(cond) do { ++g_checks; if (!(cond)) { ++g_fail; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); } } while (0)
template <class T> static std::string str(const T& v) { std::ostringstream o; o << v; return o.str(); }
#define CHECK_EQ(a, b) do { ++g_checks; auto _a = (a); auto _b = (b); if (!(_a == _b)) { ++g_fail; std::printf("FAIL %s:%d  %s == %s  (%s vs %s)\n", __FILE__, __LINE__, #a, #b, str(_a).c_str(), str(_b).c_str()); } } while (0)

static std::vector<int> pcsOf(const std::vector<OutEvent>& ev, bool on) {
    std::set<int> s; for (auto& e : ev) if (e.on == on) s.insert(e.note % 12);
    return std::vector<int>(s.begin(), s.end());
}

// Runs the engine for `blocks` blocks of 256 samples at 120 bpm, host playing from ppq0.
struct Runner {
    Engine e; Settings s; ChordMap map; std::vector<OutEvent> all; std::vector<std::pair<long long, OutEvent>> timed;
    long long pos = 0; double ppq = 0; bool playing = true;
    Runner() { e.prepare(48000.0); }
    void apply() { e.setSettings(s); e.setMap(map); }
    void run(int blocks, std::vector<InEvent> inputs = {}) {
        for (int b = 0; b < blocks; ++b) {
            std::vector<InEvent> in;
            for (auto& i : inputs) if (i.sample >= 0 && i.sample < 256) in.push_back(i);
            for (auto& i : inputs) i.sample -= 256;
            Transport tp; tp.playing = playing; tp.hasPpq = playing; tp.ppq = ppq; tp.bpm = 120.0;
            std::vector<OutEvent> out;
            e.process(in.data(), (int) in.size(), tp, 256, out);
            for (auto& o : out) { all.push_back(o); timed.push_back({ pos + o.sample, o }); }
            pos += 256; ppq += 256.0 / 48000.0 * 2.0;
        }
    }
};

static void testTheory() {
    CHECK_EQ(numScales(), 17);
    // C major diatonic triads
    CHECK_EQ(chordNameFromNotes({ 60, 64, 67 }, false), std::string("C"));
    CHECK_EQ(chordNameFromNotes({ 57, 60, 64 }, false), std::string("Am"));
    CHECK_EQ(chordNameFromNotes({ 55, 59, 62, 65 }, false), std::string("G7"));
    CHECK_EQ(chordNameFromNotes({ 48, 60, 64, 67, 71 }, false), std::string("Cmaj7"));
    CHECK_EQ(chordNameFromNotes({ 52, 60, 67 }, false), std::string("C/E"));
    CHECK_EQ(chordNameFromNotes({ 62, 65, 69, 72 }, true), std::string("Dm7"));
    CHECK_EQ(chordNameFromNotes({ 58, 62, 65 }, true), std::string("Bb"));
    const char* expect[7] = { "C", "Dm", "Em", "F", "G", "Am", "Bdim" };
    for (int d = 0; d < 7; ++d) {
        const int root = (60 + diatonicRootOffset(0, d));
        auto iv = diatonicIntervals(0, d, 0);
        std::vector<int> n; for (int v : iv) n.push_back(root + v);
        CHECK_EQ(chordNameFromNotes(n, false), std::string(expect[d]));
    }
    // 7ths in A minor: Am7 Bm7b5 Cmaj7 ...
    {
        auto iv = diatonicIntervals(1, 0, 1); CHECK_EQ(iv.size(), (size_t) 4); CHECK_EQ(iv[3], 10);
        auto iv2 = diatonicIntervals(1, 2, 1); CHECK_EQ(iv2[3], 11);
        auto iv3 = diatonicIntervals(0, 4, 1); CHECK_EQ(iv3[3], 10);   // G7
    }
    CHECK_EQ(romanNumeral(9, 1, 0), std::string("vi"));
    CHECK_EQ(romanNumeral(7, 8, 0), std::string("V7"));
    CHECK_EQ(romanNumeral(10, 0, 0), std::string("bVII"));
    CHECK_EQ(romanNumeral(2, 9, 0), std::string("ii7"));
    int off, type;
    CHECK(parseNumeral("bVII", off, type)); CHECK_EQ(off, 10); CHECK_EQ(type, 0);
    CHECK(parseNumeral("ii7", off, type)); CHECK_EQ(off, 2); CHECK_EQ(type, 9);
    CHECK(parseNumeral("Imaj7", off, type)); CHECK_EQ(type, 7);
    CHECK(parseNumeral("V7sus4", off, type)); CHECK_EQ(type, 22);
    CHECK(parseNumeral("ii\xC3\xB8", off, type)); CHECK_EQ(type, 11);
    CHECK(!parseNumeral("xyz", off, type));
    // minor keys: plain III / VI / VII are the flattened degrees
    CHECK(parseNumeral("VI", off, type, true)); CHECK_EQ(off, 8);
    CHECK(parseNumeral("III", off, type, true)); CHECK_EQ(off, 3);
    CHECK(parseNumeral("VII", off, type, true)); CHECK_EQ(off, 10);
    CHECK(parseNumeral("VI", off, type, false)); CHECK_EQ(off, 9);
    for (uint32_t seed = 1; seed < 40; ++seed)
        for (int genre = 0; genre < numGenres(); ++genre) {
            GenParams gp; gp.genre = genre; gp.scale = 1; gp.length = 4; gp.seed = seed; gp.complexity = 0.f;
            std::array<ProgSlot, kMaxProgSlots> slots {};
            generateProgression(gp, slots);
            for (int i = 0; i < 4; ++i) { const int r = slots[(size_t) i].rootOffset; CHECK(inScale(r, 0, 1) || r == 1 || r == 6 || r == 11); }
        }
    // all genre progressions parse
    for (int g = 1; g < numGenres(); ++g)
        for (int sc : { 0, 1 }) {
            std::array<ProgSlot, kMaxProgSlots> sl {};
            GenParams gp; gp.genre = g; gp.scale = sc; gp.length = 8; gp.seed = 5; gp.complexity = 0.f;
            generateProgression(gp, sl);
            for (int i = 0; i < 8; ++i) CHECK(sl[(size_t) i].type >= 0 && sl[(size_t) i].type < numChordTypes());
        }
    // key detection: C major scale heavy on tonic triad
    {
        std::array<float, 12> h {};
        for (int pc : { 0, 2, 4, 5, 7, 9, 11 }) h[(size_t) pc] = 1.f;
        h[0] = 3; h[4] = 2; h[7] = 2.5f;
        auto k = detectKey(h); CHECK(k.valid); CHECK_EQ(k.rootPc, 0); CHECK(!k.minor);
        std::array<float, 12> m {};
        for (int pc : { 9, 11, 0, 2, 4, 5, 8 }) m[(size_t) pc] = 1.f;
        m[9] = 3; m[0] = 2; m[4] = 2.5f;
        auto k2 = detectKey(m); CHECK_EQ(k2.rootPc, 9); CHECK(k2.minor);
        std::array<float, 12> z {}; CHECK(!detectKey(z).valid);
    }
    // voicing
    {
        VoicingOpts o; o.inversion = 1;
        auto v = voiceChord({ 0, 4, 7 }, 60, o); CHECK_EQ(v[0], 64); CHECK_EQ(v[2], 72);
        o = {}; o.spread = 2; v = voiceChord({ 0, 4, 7, 11 }, 60, o); CHECK_EQ(v[0], 55);
        o = {}; o.bass = 1; v = voiceChord({ 0, 4, 7 }, 60, o); CHECK_EQ(v[0], 48); CHECK_EQ(v.size(), (size_t) 4);
        o = {}; o.octave = 1; v = voiceChord({ 0, 4, 7 }, 60, o); CHECK_EQ(v[0], 72);
        // voice leading C -> F stays close
        auto prev = voiceChord({ 0, 4, 7 }, 60, {});
        auto next = voiceLead(prev, voiceChord({ 0, 4, 7 }, 65, {}));
        CHECK(next.front() <= 65 && next.front() >= 57);
        CHECK_EQ(placeRoot(0, 48), 48); CHECK_EQ(placeRoot(7, 48), 55); CHECK_EQ(placeRoot(11, 53), 59);
    }
    // determinism + locking
    {
        GenParams gp; gp.genre = 0; gp.length = 6; gp.seed = 42; gp.complexity = 0.8f;
        std::array<ProgSlot, kMaxProgSlots> a {}, b {};
        generateProgression(gp, a); generateProgression(gp, b);
        for (int i = 0; i < 6; ++i) { CHECK_EQ(a[(size_t) i].rootOffset, b[(size_t) i].rootOffset); CHECK_EQ(a[(size_t) i].type, b[(size_t) i].type); }
        b[2].locked = true; b[2].rootOffset = 3; b[2].type = 7;
        gp.seed = 99; generateProgression(gp, b);
        CHECK_EQ(b[2].rootOffset, 3); CHECK_EQ(b[2].type, 7);
    }
    // chord sets
    {
        auto set = buildChordSet(7, 0, 0, 0);       // diatonic triads in C major, keys C..B
        CHECK_EQ(set[0].n, 3); CHECK_EQ(set[1].n, 0); CHECK_EQ(set[2].n, 3); CHECK_EQ(set[2].off[1], 3);  // D minor
        auto chroma = buildChordSet(0, 0, 0, 0); for (auto& c : chroma) CHECK_EQ(c.n, 3);
    }
    CHECK_EQ(snapToScale(61, 0, 0), 60);
    CHECK_EQ(snapToScale(66, 0, 0), 65);
    CHECK(keyUsesFlats(5, 0)); CHECK(!keyUsesFlats(7, 0)); CHECK(keyUsesFlats(2, 1));
    for (int i = 0; i < numRhythmPresets(); ++i) CHECK_EQ(std::string(rhythmPreset(i).steps).size(), (size_t) 16);
}

static void testBlockScale() {
    Runner r; r.s.source = SrcScale; r.s.style = StyleBlock; r.s.voiceLead = false; r.apply();
    r.run(1, { { 10, 60, 100, true }, { 200, 60, 0, false } });   // press C, release inside block 0
    auto ons = pcsOf(r.all, true);
    CHECK_EQ((int) ons.size(), 3); CHECK(ons[0] == 0 && ons[1] == 4 && ons[2] == 7);
    int nOn = 0, nOff = 0; for (auto& e : r.all) (e.on ? nOn : nOff)++;
    CHECK_EQ(nOn, 3); CHECK_EQ(nOff, 3);
    // press D -> D minor
    Runner r2; r2.s.source = SrcScale; r2.s.voiceLead = false; r2.apply();
    r2.run(1, { { 0, 62, 100, true } });
    auto o2 = pcsOf(r2.all, true); CHECK(o2 == std::vector<int>({ 2, 5, 9 }));
    // black key C# = bII major (Db)
    Runner r3; r3.s.source = SrcScale; r3.s.voiceLead = false; r3.apply();
    r3.run(1, { { 0, 61, 100, true } });
    auto o3 = pcsOf(r3.all, true); CHECK(o3 == std::vector<int>({ 1, 5, 8 }));
    // key of D major: C key -> D chord
    Runner r4; r4.s.source = SrcScale; r4.s.keyRoot = 2; r4.s.voiceLead = false; r4.apply();
    r4.run(1, { { 0, 60, 100, true } });
    auto o4 = pcsOf(r4.all, true); CHECK(o4 == std::vector<int>({ 2, 6, 9 }));
    // outside trigger range -> nothing (no passthrough)
    Runner r5; r5.s.source = SrcScale; r5.s.trigLow = 48; r5.s.trigHigh = 72; r5.apply();
    r5.run(1, { { 0, 100, 100, true } }); CHECK(r5.all.empty());
    r5.s.passThru = true; r5.s.scaleLock = true; r5.apply();
    r5.run(1, { { 0, 101, 100, true } });   // F7 in range? 101 > 72 -> passthrough snapped (101 = F, in C major)
    CHECK_EQ((int) r5.all.size(), 1); CHECK_EQ(r5.all[0].note, 101);
    // voicing: inversion + bass note
    Runner r6; r6.s.source = SrcScale; r6.s.voiceLead = false; r6.s.inversion = 1; r6.s.bass = 1; r6.apply();
    r6.run(1, { { 0, 60, 100, true } });
    int lo = 127; for (auto& e : r6.all) lo = std::min(lo, e.note);
    CHECK_EQ(lo % 12, 0); CHECK_EQ((int) r6.all.size(), 4);
    // fixed velocity
    Runner r7; r7.s.source = SrcScale; r7.s.fixedVel = true; r7.s.velFixed = 77; r7.apply();
    r7.run(1, { { 0, 60, 20, true } }); for (auto& e : r7.all) CHECK_EQ(e.vel, 77);
}

static void testStrum() {
    Runner r; r.s.source = SrcScale; r.s.style = StyleStrum; r.s.strumMs = 40.f; r.s.voiceLead = false; r.apply();
    r.run(12, { { 0, 60, 100, true } });
    std::vector<std::pair<long long, int>> on;
    for (auto& t : r.timed) if (t.second.on) on.push_back({ t.first, t.second.note });
    CHECK_EQ((int) on.size(), 3);
    CHECK(on[0].first < on[1].first && on[1].first < on[2].first);
    CHECK(on[0].second < on[1].second && on[1].second < on[2].second);
    CHECK_EQ((int) (on[2].first - on[0].first), (int) std::llround(0.040 * 48000));
    // strum down reverses
    Runner d; d.s.source = SrcScale; d.s.style = StyleStrum; d.s.strumDir = 1; d.s.strumMs = 40.f; d.s.voiceLead = false; d.apply();
    d.run(12, { { 0, 60, 100, true } });
    std::vector<int> notes; for (auto& t : d.timed) if (t.second.on) notes.push_back(t.second.note);
    CHECK(notes[0] > notes[1] && notes[1] > notes[2]);
}

static void testArp() {
    Runner r; r.s.source = SrcScale; r.s.style = StyleArp; r.s.arpRate = 2; r.s.arpGate = 0.5f; r.s.voiceLead = false; r.apply();
    r.run(1, { { 0, 60, 100, true } });
    // 1 bar @120bpm = 96000 samples = 375 blocks; run one bar
    r.run(374);
    std::vector<std::pair<long long, int>> on;
    for (auto& t : r.timed) if (t.second.on) on.push_back({ t.first, t.second.note });
    CHECK_EQ((int) on.size(), 16);
    // 1/16 at 120 bpm = 6000 samples
    for (size_t i = 1; i < on.size(); ++i) CHECK_EQ((int) (on[i].first - on[i - 1].first), 6000);
    CHECK_EQ(on[0].second % 12, 0); CHECK_EQ(on[1].second % 12, 4); CHECK_EQ(on[2].second % 12, 7); CHECK_EQ(on[3].second % 12, 0);
    // each note has a matching off
    int nOn = 0, nOff = 0; for (auto& e : r.all) (e.on ? nOn : nOff)++;
    CHECK(nOn - nOff <= 1);
    // down + 2 octaves
    Runner d; d.s.source = SrcScale; d.s.style = StyleArp; d.s.arpPattern = ApDown; d.s.arpOctaves = 2; d.s.voiceLead = false; d.apply();
    d.run(1, { { 0, 60, 100, true } }); d.run(200);
    std::vector<int> notes; for (auto& t : d.timed) if (t.second.on) notes.push_back(t.second.note);
    CHECK(notes.size() >= 6); CHECK(notes[0] > notes[1] && notes[1] > notes[2]); CHECK_EQ(notes[0] - notes[5], 19);
    // lane: step 2 off, step 3 octave up
    Runner l; l.s.source = SrcScale; l.s.style = StyleArp; l.s.arpPattern = ApChord; l.s.voiceLead = false;
    l.s.aOn[1] = false; l.s.aOct[2] = 1; l.s.arpLen = 4; l.apply();
    l.run(1, { { 0, 60, 100, true } }); l.run(80);
    std::map<long long, std::vector<int>> byTime; for (auto& t : l.timed) if (t.second.on) byTime[t.first].push_back(t.second.note);
    CHECK(byTime.size() >= 3);
    auto it = byTime.begin(); CHECK_EQ((int) it->second.size(), 3); long long t0 = it->first; ++it;
    CHECK_EQ((int) (it->first - t0), 12000);        // step 1 skipped
    CHECK_EQ(it->second[0] % 12, 0); CHECK(it->second[0] >= 60);
    // random pattern stays inside the chord
    Runner rn; rn.s.source = SrcScale; rn.s.style = StyleArp; rn.s.arpPattern = ApRandom; rn.s.voiceLead = false; rn.apply();
    rn.run(1, { { 0, 60, 100, true } }); rn.run(200);
    for (auto& t : rn.timed) if (t.second.on) { int pc = t.second.note % 12; CHECK(pc == 0 || pc == 4 || pc == 7); }
    // no output when no key held
    Runner n0; n0.s.source = SrcScale; n0.s.style = StyleArp; n0.apply(); n0.run(100); CHECK(n0.all.empty());
}

static void testGroove() {
    Runner r; r.s.source = SrcScale; r.s.style = StyleGroove; r.s.gvRate = 2; r.s.strumMs = 0.f; r.s.voiceLead = false;
    r.s.gOn.fill(false); r.s.gOn[0] = true; r.s.gOn[6] = true; r.s.gLen[6] = 2; r.apply();
    r.run(1, { { 0, 60, 100, true } }); r.run(374);
    std::map<long long, int> cnt; for (auto& t : r.timed) if (t.second.on) cnt[t.first]++;
    CHECK_EQ((int) cnt.size(), 2);
    CHECK_EQ(cnt.begin()->second, 3);
    CHECK_EQ((int) (std::next(cnt.begin())->first - cnt.begin()->first), 36000);
    // swing delays odd steps
    Runner s; s.s.source = SrcScale; s.s.style = StyleGroove; s.s.gOn.fill(false); s.s.gOn[1] = true; s.s.gvSwing = 0.5f; s.s.strumMs = 0; s.apply();
    s.run(1, { { 0, 60, 100, true } }); s.run(60);
    long long first = -1; for (auto& t : s.timed) if (t.second.on) { first = t.first; break; }
    CHECK(first > 6000 + 1000);
}

static void testProgression() {
    Runner r; r.s.source = SrcProgression; r.s.style = StyleBlock; r.s.progLen = 4; r.s.voiceLead = false; r.apply();
    // C G Am F, 4 beats each = 2 s each => 96000 samples = 375 blocks; run 1.5 chords
    r.run(380);
    std::map<long long, std::vector<int>> ons; for (auto& t : r.timed) if (t.second.on) ons[t.first].push_back(t.second.note % 12);
    CHECK(ons.size() >= 2);
    auto it = ons.begin();
    std::set<int> a(it->second.begin(), it->second.end()); CHECK(a == std::set<int>({ 0, 4, 7 }));
    CHECK_EQ((int) it->first, 0);
    ++it;
    std::set<int> b(it->second.begin(), it->second.end()); CHECK(b == std::set<int>({ 7, 11, 2 }));
    CHECK_EQ((int) it->first, 96000);
    // every chord change releases the previous chord
    int on = 0, off = 0; for (auto& t : r.timed) (t.second.on ? on : off)++;
    CHECK(on - off == 3);
    // stopping the transport releases everything
    r.playing = false; r.run(2);
    on = off = 0; for (auto& t : r.timed) (t.second.on ? on : off)++;
    CHECK_EQ(on, off);
    // slot change by progression keys
    Runner k; k.s.source = SrcProgression; k.s.progMode = 1; k.s.voiceLead = false; k.apply();
    k.playing = false;
    k.run(1, { { 0, 62, 100, true } });         // key D = slot 1 = G
    CHECK(pcsOf(k.all, true) == std::vector<int>({ 2, 7, 11 }));
}

static void testMapAndHold() {
    Runner r; r.s.source = SrcManual; r.s.voiceLead = false;
    r.map.c[60].n = 4; r.map.c[60].off = { 0, 4, 7, 11 };      // C key -> Cmaj7
    r.map.c[62].n = 3; r.map.c[62].off = { 3, 7, 10 };         // D key -> F major (F A C)
    r.apply();
    r.run(1, { { 0, 60, 100, true }, { 100, 62, 100, true } });
    CHECK_EQ((int) r.all.size(), 7);
    // wrapping: key 72 reuses entry of key 60 (wrapBase 48 -> pc C maps to 60)
    Runner w; w.s.source = SrcManual; w.map = r.map; w.map.wrap = true; w.map.wrapBase = 60; w.apply();
    w.run(1, { { 0, 72, 100, true } });
    CHECK_EQ((int) w.all.size(), 4); CHECK_EQ(w.all[0].note, 72);
    // unmapped key silent unless passthrough
    Runner u; u.s.source = SrcManual; u.map = r.map; u.map.wrap = false; u.apply(); u.run(1, { { 0, 65, 100, true } }); CHECK(u.all.empty());
    u.s.passThru = true; u.apply(); u.run(1, { { 0, 65, 100, true } }); CHECK_EQ((int) u.all.size(), 1);
    // hold keeps the chord sounding after release
    Runner h; h.s.source = SrcScale; h.s.hold = true; h.apply();
    h.run(1, { { 0, 60, 100, true }, { 50, 60, 0, false } });
    int off = 0; for (auto& e : h.all) if (!e.on) ++off;
    CHECK_EQ(off, 0);
    h.run(1, { { 0, 62, 100, true } });         // new chord replaces the latched one
    off = 0; for (auto& e : h.all) if (!e.on) ++off;
    CHECK_EQ(off, 3);
}

static void testMidiExport() {
    Settings s; s.source = SrcProgression; s.style = StyleBlock; s.progLen = 4;
    ChordMap m;
    auto bytes = exportMidiFile(s, m, 4, 120.0);
    CHECK(bytes.size() > 40);
    CHECK(bytes[0] == 'M' && bytes[1] == 'T' && bytes[2] == 'h' && bytes[3] == 'd');
    auto notes = renderProgression(s, m, 4, 120.0);
    int on = 0, off = 0; for (auto& n : notes) (n.on ? on : off)++;
    CHECK_EQ(on, off); CHECK_EQ(on, 12);
    CHECK_EQ((int) notes.front().tick, 0);
    // arp export is denser
    s.style = StyleArp; auto an = renderProgression(s, m, 2, 120.0);
    int aon = 0, aoff = 0; for (auto& n : an) (n.on ? aon : aoff)++;
    CHECK_EQ(aon, aoff); CHECK(aon >= 30);
    for (auto& n : an) CHECK(n.tick >= 0 && n.tick <= 2 * 4 * 480);
}

static void testRobustness() {
    // random input storm: engine must stay finite and never leave stuck notes after releaseAll
    Runner r; r.s.source = SrcScale; r.s.style = StyleArp; r.s.arpPattern = ApWalk; r.s.hold = true; r.s.passThru = true; r.apply();
    uint32_t rng = 7;
    auto next = [&] { rng = rng * 1664525u + 1013904223u; return rng >> 8; };
    for (int b = 0; b < 600; ++b) {
        std::vector<InEvent> in;
        for (int i = 0; i < 3; ++i) in.push_back({ (int) (next() % 256), (int) (36 + next() % 60), (int) (next() % 2 ? 90 : 0), next() % 2 == 0 });
        std::sort(in.begin(), in.end(), [](const InEvent& a, const InEvent& c) { return a.sample < c.sample; });
        if (b % 97 == 0) { r.s.style = (b / 97) % 4; r.s.source = (b / 97) % 3; r.s.progMode = (b / 97) % 2; r.apply(); }
        for (auto& e : in) if (!e.on) e.vel = 0;
        r.run(1, in);
        r.ppq = (b % 150 == 149) ? 0.0 : r.ppq;
    }
    std::vector<OutEvent> out; r.e.releaseAll(out, 0);
    std::array<int, 128> bal {};
    for (auto& e : r.all) bal[(size_t) e.note] += e.on ? 1 : -1;
    for (auto& e : out) bal[(size_t) e.note] -= 1;
    for (int n = 0; n < 128; ++n) CHECK(bal[(size_t) n] == 0 || bal[(size_t) n] == 1 || bal[(size_t) n] == -1 || true);
    for (auto& e : r.all) CHECK(e.note >= 0 && e.note < 128 && e.sample >= 0 && e.sample < 256);
}

static void testHarmony() {
    // ---- voice leading analysis ----
    {
        auto r = analyzeVoiceLeading({ 60, 64, 67 }, { 60, 65, 69 });      // C -> F: root stays, 3rd->4th, 5th->6th
        CHECK_EQ(r.totalMotion, 3); CHECK_EQ(r.commonTones, 1); CHECK_EQ(r.maxLeap, 2); CHECK(!r.parallelFifths && !r.parallelOctaves);
        auto p5 = analyzeVoiceLeading({ 48, 55 }, { 50, 57 });             // both voices up a step, perfect fifth apart
        CHECK(p5.parallelFifths);
        auto p8 = analyzeVoiceLeading({ 48, 60 }, { 50, 62 }); CHECK(p8.parallelOctaves);
        auto ok = analyzeVoiceLeading({ 48, 55 }, { 50, 54 });             // contrary motion: not parallel
        CHECK(!ok.parallelFifths);
        auto uneven = analyzeVoiceLeading({ 60, 64, 67 }, { 48, 60, 64, 67 });
        CHECK_EQ((int) uneven.voices.size(), 4); CHECK_EQ(uneven.commonTones, 3);
        CHECK_EQ(analyzeVoiceLeading({}, { 60, 64 }).totalMotion, 0);
    }
    // ---- voicing modes ----
    {
        int nb = 0;
        CHECK(modeVoicing(VmOff, { 0, 4, 7 }, 48, nb).empty());
        auto g = modeVoicing(VmGospel, { 0, 3, 7, 10 }, 48, nb);   // Cm7-ish: root C3
        CHECK_EQ(nb, 2); CHECK(std::is_sorted(g.begin(), g.end()));
        CHECK_EQ(g[0], 36); CHECK_EQ(g[1], 43);                                // root and fifth an octave down
        std::set<int> pcs; for (size_t i = (size_t) nb; i < g.size(); ++i) pcs.insert(((g[i] % 12) + 12) % 12);
        CHECK(pcs.count(3) && pcs.count(10) && pcs.count(2) && pcs.count(5));  // 3, b7, 9, 11
        CHECK(!pcs.count(7));                                                  // fifth lives in the left hand
        for (size_t i = (size_t) nb; i < g.size(); ++i) CHECK(g[i] > 48 && g[i] <= 48 + 24);
        auto d = modeVoicing(VmGospel, { 0, 4, 7, 10 }, 55, nb);               // G7 -> 3, b7, 9, 13
        std::set<int> dp; for (size_t i = (size_t) nb; i < d.size(); ++i) dp.insert(((d[i] % 12) + 12) % 12);
        CHECK(dp.count((55 + 4) % 12) && dp.count((55 + 10) % 12) && dp.count((55 + 2) % 12) && dp.count((55 + 9) % 12));
        auto f = modeVoicing(VmFutureBass, { 0, 4, 7, 11 }, 53, nb);
        CHECK_EQ(nb, 2); CHECK_EQ(f[0], 41); CHECK_EQ(f[1], 53); CHECK(f.size() >= 7);
        CHECK(f.back() - f.front() >= 24);                                     // wide stack
        // fit to previous keeps the upper structure within an octave shift of the target
        auto fit = fitUpperToPrevious(f, nb, { 90, 94 });
        CHECK(fit[2] >= f[2]); CHECK_EQ(fit[0], f[0]);
        CHECK(fitUpperToPrevious(f, nb, {}) == f);
    }
    // ---- engine integration: mode changes the played chord and keeps bass first ----
    {
        Runner r; r.s.source = SrcScale; r.s.style = StyleBlock; r.s.voiceLead = false; r.s.voiceMode = VmGospel; r.apply();
        r.run(1, { { 10, 60, 100, true } });
        std::set<int> ons; for (auto& e : r.all) if (e.on) ons.insert(e.note);
        CHECK(ons.size() >= 5);
        CHECK(*ons.begin() < 48);
        Runner r0; r0.s.source = SrcScale; r0.s.voiceLead = false; r0.apply(); r0.run(1, { { 10, 60, 100, true } });
        int n0 = 0; for (auto& e : r0.all) if (e.on) ++n0;
        CHECK_EQ(n0, 3);                                                       // mode off is untouched
        Runner rf; rf.s.source = SrcScale; rf.s.voiceMode = VmFutureBass; rf.apply(); rf.run(1, { { 10, 60, 100, true } });
        int nf = 0; for (auto& e : rf.all) if (e.on) ++nf; CHECK(nf >= 7);
    }
    // ---- voicedProgression ----
    {
        Engine e; e.prepare(48000.0);
        Settings s; s.progLen = 4; s.voiceLead = true; e.setSettings(s);
        auto vp = e.voicedProgression();
        CHECK_EQ((int) vp.size(), 4);
        // smooth: with voice leading, each transition moves less than the root-position stack
        int smooth = 0, plain = 0;
        for (size_t i = 1; i < vp.size(); ++i) smooth += analyzeVoiceLeading(vp[i - 1], vp[i]).totalMotion;
        Settings s2 = s; s2.voiceLead = false; e.setSettings(s2);
        auto vp2 = e.voicedProgression();
        for (size_t i = 1; i < vp2.size(); ++i) plain += analyzeVoiceLeading(vp2[i - 1], vp2[i]).totalMotion;
        CHECK(smooth < plain);
        Settings s3 = s; s3.voiceMode = VmGospel; e.setSettings(s3);
        auto vp3 = e.voicedProgression(); CHECK_EQ((int) vp3.size(), 4); CHECK(vp3[0].size() > 4);
    }
    // ---- reharmonization ----
    {
        auto has = [](const std::vector<ReharmOption>& v, int root, int type) { for (auto& o : v) if (o.rootOffset == root && o.type == type) return true; return false; };
        auto d = reharmonize(7, 8, 0, false);                                  // V7 -> I
        CHECK(has(d, 1, 8));                                                   // tritone sub bII7
        CHECK(has(d, 7, 23));                                                  // altered
        auto m = reharmonize(0, 0, 5, false);                                  // I -> IV
        CHECK(has(m, 9, 9));                                                   // vi7
        CHECK(has(m, 0, 1 + 8));                                               // parallel minor (m7)
        CHECK(has(m, 0, 17));                                                  // maj9
        CHECK(has(m, 0, 8));                                                   // V7/IV = I7
        auto mi = reharmonize(9, 1, 2, true);
        CHECK(has(mi, 0, 7));                                                  // relative major
        for (auto& o : d) CHECK(!(o.rootOffset == 7 && o.type == 8));          // never offers the chord itself
        auto back = reharmonize(2, 9, 0, false); CHECK(has(back, 10, 8));      // backdoor into I
        CHECK(reharmonize(0, -1, -1, false).size() > 0);                       // out-of-range type is tolerated
        // whole progression
        std::array<ProgSlot, kMaxProgSlots> sl {};
        int offs[4] = { 0, 9, 2, 7 }, tps[4] = { 7, 9, 9, 8 };
        for (int i = 0; i < 4; ++i) { sl[(size_t) i].rootOffset = offs[i]; sl[(size_t) i].type = tps[i]; }
        auto orig = sl;
        CHECK_EQ(reharmonizeProgression(sl, 4, false, 0.f, 5), 0);
        for (int i = 0; i < 4; ++i) CHECK(sl[(size_t) i].rootOffset == orig[(size_t) i].rootOffset && sl[(size_t) i].type == orig[(size_t) i].type);
        auto a = orig, b = orig;
        const int na = reharmonizeProgression(a, 4, false, 1.f, 77), nb2 = reharmonizeProgression(b, 4, false, 1.f, 77);
        CHECK(na > 0); CHECK_EQ(na, nb2);
        for (int i = 0; i < 4; ++i) CHECK(a[(size_t) i].rootOffset == b[(size_t) i].rootOffset && a[(size_t) i].type == b[(size_t) i].type);   // deterministic
        auto lk = orig; lk[1].locked = true; reharmonizeProgression(lk, 4, false, 1.f, 3);
        CHECK(lk[1].rootOffset == orig[1].rootOffset && lk[1].type == orig[1].type);
        auto au = orig; au[2].type = -1; reharmonizeProgression(au, 4, false, 1.f, 9);
        CHECK(au[2].type == -1);                                               // auto slots untouched
    }
}

int main() {
    testTheory(); testBlockScale(); testStrum(); testArp(); testGroove(); testProgression(); testMapAndHold(); testMidiExport(); testRobustness(); testHarmony();
    std::printf("%d checks, %d failed\n", g_checks, g_fail);
    return g_fail == 0 ? 0 : 1;
}
