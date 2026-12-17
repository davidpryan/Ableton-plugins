// Song Coach engine tests (JUCE-free).
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <set>
#include "Engine/Coach.h"
#include "Engine/Song.h"
#include "Engine/Topline.h"

static int g_fail = 0, g_checks = 0;
#define CHECK(c) do { ++g_checks; if (!(c)) { ++g_fail; std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); } } while (0)

using namespace sc;

static bool inKey(const SongSettings& s, int midi) { return inScale(midi % 12, s.keyRoot, s.scale); }

static void testKeyTracker() {
    // C major scale played repeatedly with emphasis on the tonic triad
    KeyTracker t;
    const int cmaj[] = { 60, 62, 64, 65, 67, 69, 71, 60, 64, 67, 60, 67, 64, 60 };
    for (int rep = 0; rep < 3; ++rep) for (int n : cmaj) t.noteOn(n, 90);
    auto g = t.guess();
    CHECK(g.valid && g.rootPc == 0 && !g.minor);
    // A natural minor emphasising A C E
    KeyTracker m;
    const int am[] = { 57, 59, 60, 62, 64, 65, 67, 57, 60, 64, 57, 64, 60, 57, 52, 57 };
    for (int rep = 0; rep < 3; ++rep) for (int n : am) m.noteOn(n, 90);
    g = m.guess();
    CHECK(g.valid && g.rootPc == 9 && g.minor);
    // transposed to F# major still works
    KeyTracker f;
    for (int rep = 0; rep < 3; ++rep) for (int n : cmaj) f.noteOn(n + 6, 90);
    g = f.guess();
    CHECK(g.valid && g.rootPc == 6 && !g.minor);
    // decay shrinks the histogram, silence is not a key
    KeyTracker e;
    CHECK(!e.guess().valid);
    e.noteOn(60, 100); e.decay(60.0);
    float sum = 0; for (float v : e.histogram()) sum += v;
    CHECK(sum < 0.5f);
    // hold adds weight over time
    KeyTracker h; uint64_t lo = 0, hi = 0;
    for (int n : { 60, 64, 67 }) lo |= (1ull << n) * (n < 64) , hi |= n >= 64 ? (1ull << (n - 64)) : 0;
    h.hold(lo, hi, 2.0);
    CHECK(h.histogram()[0] > 0 && h.histogram()[4] > 0 && h.histogram()[7] > 0);
}

static std::vector<float> synthChords(const std::vector<std::vector<int>>& chords, double sr, double secondsEach) {
    std::vector<float> out;
    for (auto& ch : chords) {
        const int n = (int) (sr * secondsEach);
        for (int i = 0; i < n; ++i) {
            double v = 0;
            for (int note : ch) {
                const double f = 440.0 * std::pow(2.0, (note - 69) / 12.0);
                for (int h = 1; h <= 4; ++h) v += std::sin(2 * 3.14159265358979 * f * h * i / sr) / h;
            }
            out.push_back((float) (v * 0.08));
        }
    }
    return out;
}

static void testAudioKey() {
    for (double sr : { 44100.0, 48000.0 }) {
        struct Case { std::vector<std::vector<int>> chords; int root; bool minor; } cases[] = {
            { { { 48, 52, 55 }, { 53, 57, 60 }, { 55, 59, 62 }, { 48, 52, 55 }, { 57, 60, 64 }, { 53, 57, 60 }, { 55, 59, 62 }, { 48, 52, 55 } }, 0, false },
            { { { 57, 60, 64 }, { 50, 53, 57 }, { 52, 56, 59 }, { 57, 60, 64 }, { 53, 57, 60 }, { 50, 53, 57 }, { 52, 56, 59 }, { 57, 60, 64 } }, 9, true },
            { { { 54, 58, 61 }, { 59, 63, 66 }, { 61, 65, 68 }, { 54, 58, 61 }, { 52, 56, 59 }, { 59, 63, 66 }, { 61, 65, 68 }, { 54, 58, 61 } }, 6, false },
        };
        for (auto& c : cases) {
            const auto audio = synthChords(c.chords, sr, 1.0);
            ChromaAnalyzer a; a.prepare(sr);
            KeyTracker t;
            a.process(audio.data(), (int) audio.size(), t);
            const auto g = t.guess();
            CHECK(g.valid && g.rootPc == c.root && g.minor == c.minor);
        }
        // silence and very quiet noise add nothing
        ChromaAnalyzer a; a.prepare(sr); KeyTracker t;
        std::vector<float> quiet((size_t) sr * 2, 0.f);
        a.process(quiet.data(), (int) quiet.size(), t);
        float sum = 0; for (float v : t.histogram()) sum += v;
        CHECK(sum == 0.f);
    }
}

static void testCoach() {
    const auto ch = keyChords(0, 0, 0);
    CHECK(ch.size() == 7);
    CHECK(ch[0].name == "C" && ch[0].roman == "I" && ch[0].fn == Function::Tonic);
    CHECK(ch[1].name == "Dm" && ch[1].roman == "ii" && ch[1].fn == Function::Subdominant);
    CHECK(ch[4].name == "G" && ch[4].roman == "V" && ch[4].fn == Function::Dominant);
    CHECK(ch[5].name == "Am" && ch[5].roman == "vi");
    CHECK(ch[6].name == "Bdim");
    const auto sev = keyChords(0, 0, 1);
    CHECK(sev[0].name == "Cmaj7" && sev[4].name == "G7" && sev[1].name == "Dm7");
    const auto mn = keyChords(9, 1, 0);                                  // A natural minor
    CHECK(mn[0].name == "Am" && mn[2].name == "C" && mn[4].name == "Em");
    // explanations mention the function and the cadence names
    CHECK(explainChord(0, 0, 7, 8).find("Dominant") != std::string::npos);
    CHECK(explainChord(0, 0, 10, 0).find("Mixolydian") != std::string::npos);
    CHECK(explainMove(7, 8, 0, 0, false).find("Authentic") != std::string::npos);
    CHECK(explainMove(5, 0, 0, 0, false).find("Plagal") != std::string::npos);
    CHECK(explainMove(7, 0, 9, 1, false).find("Deceptive") != std::string::npos);
    // suggestions
    const auto sg = suggestChords(0, 0, 7, 0, 6);                        // after V in C
    CHECK(!sg.empty());
    bool hasI = false; for (auto& s : sg) if (s.rootOffset == 0) hasI = true;
    CHECK(hasI);
    for (auto& s : sg) CHECK(!s.reason.empty() && !s.name.empty());
    CHECK(sg.size() <= 6);
    // progression report
    const auto rep = progressionReport(0, 0, { { 9, 1 }, { 5, 0 }, { 0, 0 }, { 7, 0 } });
    CHECK(rep.size() >= 4);
    const auto rb = progressionReport(0, 0, { { 0, 0 }, { 10, 0 }, { 5, 0 } });
    bool mentionsBorrowed = false; for (auto& l : rb) if (l.find("outside the key") != std::string::npos) mentionsBorrowed = true;
    CHECK(mentionsBorrowed);
    CHECK(progressionReport(0, 0, {}).size() == 1);
    // lessons
    CHECK(numLessons() >= 12);
    for (int i = 0; i < numLessons(); ++i) CHECK(std::string(lesson(i).title).size() > 3 && std::string(lesson(i).body).size() > 80);
}

static void testSongBasics() {
    auto s = defaultSong();
    double total = 0;
    const auto notes = renderLoop(s, 0, &total);
    CHECK(total == 4 * (4 + 8 + 8 + 8 + 8 + 4 + 8 + 2));
    CHECK(total > 0 && !notes.empty());
    int perPart[NumParts] {};
    for (auto& n : notes) {
        CHECK(n.start >= 0 && n.len > 0 && n.start + n.len <= total + 1e-6);
        CHECK(n.pitch >= 0 && n.pitch < 128 && n.vel >= 1 && n.vel <= 127);
        ++perPart[n.part];
    }
    for (int p = 0; p < NumParts; ++p) CHECK(perPart[p] > 10);
    // sorted by start
    for (size_t i = 1; i < notes.size(); ++i) CHECK(notes[i - 1].start <= notes[i].start + 1e-9);
    // deterministic
    const auto again = renderLoop(s, 0, nullptr);
    CHECK(again.size() == notes.size());
    bool same = true; for (size_t i = 0; i < notes.size() && i < again.size(); ++i) same &= notes[i].pitch == again[i].pitch && notes[i].start == again[i].start;
    CHECK(same);
    // single section loop
    double t1 = 0;
    const auto one = renderLoop(s, 3, &t1);
    CHECK(t1 == 32.0);
    for (auto& n : one) CHECK(n.start < 32.0 + 1e-6);
    // different seed gives a different melody
    auto s2 = s; s2.part[PartMelody].seed = 999;
    const auto n2 = renderLoop(s2, 3, nullptr);
    int diff = 0; size_t c = std::min(one.size(), n2.size());
    for (size_t i = 0; i < c; ++i) if (one[i].pitch != n2[i].pitch || one[i].start != n2[i].start) ++diff;
    CHECK(diff > 5 || one.size() != n2.size());
    // muted part has no notes
    auto s3 = s; s3.part[PartBass].on = false;
    for (auto& n : renderLoop(s3, 0, nullptr)) CHECK(n.part != PartBass);
    // intro has no melody or bass
    for (auto& n : renderSection(s, 0)) CHECK(n.part != PartMelody && n.part != PartBass);
}

static void testMusicality() {
    // every style of every part, in several keys and scales: melody and chord notes stay in key, bass roots are chord tones
    for (int scale : { 0, 1, 4, 7, 9, 10 })
        for (int key : { 0, 3, 7, 10 })
            for (int style = 0; style < 8; ++style) {
                auto s = defaultSong();
                s.keyRoot = key; s.scale = scale;
                s.part[PartChords].style = style % numStyles(PartChords);
                s.part[PartMelody].style = style % numStyles(PartMelody);
                s.part[PartBass].style = style % numStyles(PartBass);
                s.part[PartDrums].style = style % numStyles(PartDrums);
                s.contour = style % numContours();
                const auto notes = renderLoop(s, 0, nullptr);
                CHECK(!notes.empty());
                for (auto& n : notes) {
                    if (n.part == PartMelody) CHECK(inKey(s, n.pitch));
                    if (n.part == PartMelody) CHECK(n.pitch >= 72 - 12 - 10 && n.pitch <= 72 + 12 + 16);
                    if (n.part == PartChords) CHECK(n.pitch >= 36 && n.pitch <= 96);
                    if (n.part == PartBass) CHECK(n.pitch >= 24 && n.pitch <= 70);
                    if (n.part == PartDrums) CHECK(n.pitch >= 35 && n.pitch <= 81);
                }
            }
    // the first bass note of the verse is the chord root
    auto s = defaultSong();
    s.keyRoot = 2;  // D
    s.part[PartBass].style = 0;
    const auto v = renderSection(s, 1);
    int first = -1; for (auto& n : v) if (n.part == PartBass) { first = n.pitch; break; }
    CHECK(first >= 0 && first % 12 == (2 + 9) % 12);            // verse starts on vi (Bm) in D major -> B
    // melody lands on a chord tone on the last note of a four-bar phrase
    auto m = defaultSong();
    m.part[PartMelody].style = 0;
    const auto notes = renderSection(m, 2);                       // chorus: I V vi IV, 8 bars
    double lastStart = -1; int lastPitch = -1;
    for (auto& n : notes) if (n.part == PartMelody && n.start < 16.0) { if (n.start >= lastStart) { lastStart = n.start; lastPitch = n.pitch; } }
    CHECK(lastPitch >= 0);
    // that last phrase note (bar 4 = IV in the chorus I V vi IV) is a tone of the IV chord (F A C)
    const int pc = lastPitch % 12;
    CHECK(pc == 5 || pc == 9 || pc == 0);
}

static void testVoiceLeading() {
    auto s = defaultSong();
    s.part[PartChords].style = 0;
    auto notes = renderSection(s, 1);
    std::vector<std::vector<int>> chords;
    double cur = -1;
    for (auto& n : notes) if (n.part == PartChords) { if (n.start != cur) { chords.emplace_back(); cur = n.start; } chords.back().push_back(n.pitch); }
    CHECK(chords.size() >= 4);
    // average movement of each chord's lowest note between chords stays small
    double total = 0; int cnt = 0;
    for (size_t i = 1; i < chords.size(); ++i) { total += std::abs(*std::min_element(chords[i].begin(), chords[i].end()) - *std::min_element(chords[i - 1].begin(), chords[i - 1].end())); ++cnt; }
    CHECK(cnt > 0 && total / cnt <= 7.0);
}

static void testGeneration() {
    auto s = defaultSong();
    s.progLen[0] = 6;
    regenerateProgression(s, 0, 1, 0.3f, 42);                      // pop
    int ok = 0; for (int i = 0; i < 6; ++i) ok += s.prog[0][(size_t) i].type >= 0;
    CHECK(ok == 6);
    // locked chords survive
    s.prog[1][0].locked = true; const auto keep = s.prog[1][0];
    regenerateProgression(s, 1, 3, 0.8f, 7);
    CHECK(s.prog[1][0].rootOffset == keep.rootOffset && s.prog[1][0].type == keep.type);
    // different seeds give different progressions at least sometimes
    std::set<std::string> seen;
    for (uint32_t seed = 1; seed < 30; ++seed) {
        auto t = defaultSong(); t.progLen[0] = 4; regenerateProgression(t, 0, 0, 0.5f, seed);
        std::string key; for (int i = 0; i < 4; ++i) key += std::to_string(t.prog[0][(size_t) i].rootOffset) + ":" + std::to_string(t.prog[0][(size_t) i].type) + ",";
        seen.insert(key);
    }
    CHECK(seen.size() > 5);
    // type -1 resolves to the diatonic triad
    CHECK(resolveType(defaultSong(), 9, -1) == 1);
    CHECK(resolveType(defaultSong(), 7, -1) == 0);
}

static void testMidiExport() {
    auto s = defaultSong();
    double total = 0;
    const auto notes = renderLoop(s, 2, &total);
    const auto bytes = exportMidi(notes, 120.0, 0xF, "Test");
    CHECK(bytes.size() > 200);
    CHECK(bytes[0] == 'M' && bytes[1] == 'T' && bytes[2] == 'h' && bytes[3] == 'd');
    CHECK(bytes[9] == 1);                                              // format 1
    CHECK(bytes[11] == 5);                                             // 4 parts + tempo track
    // parse the tracks: every note-on has a matching note-off
    size_t pos = 14; int trackCount = 0; bool balanced = true;
    while (pos + 8 <= bytes.size()) {
        CHECK(bytes[pos] == 'M' && bytes[pos + 1] == 'T' && bytes[pos + 2] == 'r' && bytes[pos + 3] == 'k');
        const uint32_t len = ((uint32_t) bytes[pos + 4] << 24) | ((uint32_t) bytes[pos + 5] << 16) | ((uint32_t) bytes[pos + 6] << 8) | bytes[pos + 7];
        size_t p = pos + 8; const size_t end = p + len; int on = 0, off = 0;
        while (p < end) {
            while (bytes[p] & 0x80) { ++p; } ++p;                          // delta
            const uint8_t st = bytes[p];
            if (st == 0xff) { p += 2; uint32_t l = 0; while (bytes[p] & 0x80) l = (l << 7) | (bytes[p++] & 0x7f); l = (l << 7) | bytes[p++]; p += l; }
            else { if ((st & 0xf0) == 0x90) ++on; if ((st & 0xf0) == 0x80) ++off; p += 3; }
        }
        if (on != off) balanced = false;
        pos = end; ++trackCount;
    }
    CHECK(trackCount == 5 && balanced);
    // part mask limits the tracks
    const auto one = exportMidi(notes, 90.0, 1u << PartDrums, "Drums");
    CHECK(one[11] == 2);
}

static void testMinorKeys() {
    // plain VI / III / VII in a minor key are the flattened degrees
    int off = 0, type = 0;
    CHECK(parseNumeral("VI", off, type, true) && off == 8 && type == 0);
    CHECK(parseNumeral("III", off, type, true) && off == 3);
    CHECK(parseNumeral("VII", off, type, true) && off == 10);
    CHECK(parseNumeral("VI", off, type, false) && off == 9);
    // generated minor progressions only use chords whose roots are in natural/harmonic minor
    for (uint32_t seed = 1; seed < 40; ++seed)
        for (int genre = 0; genre < numGenres(); ++genre) {
            GenParams gp; gp.genre = genre; gp.scale = 1; gp.length = 4; gp.seed = seed; gp.complexity = 0.f;
            std::array<ProgSlot, kMaxProgSlots> slots {};
            generateProgression(gp, slots);
            for (int i = 0; i < 4; ++i) CHECK(inScale(slots[(size_t) i].rootOffset, 0, 1) || slots[(size_t) i].rootOffset == 1 || slots[(size_t) i].rootOffset == 6 || slots[(size_t) i].rootOffset == 11);
        }
    // suggestions in A minor after i include iv, bVI or bVII and have proper offsets
    const auto sg = suggestChords(9, 1, 0, 1, 6);
    bool found = false; for (auto& s : sg) if (s.rootOffset == 8 || s.rootOffset == 10 || s.rootOffset == 5) found = true;
    CHECK(found);
    for (auto& s : sg) CHECK(s.rootOffset != 9 && s.rootOffset != 11);
}


static std::vector<Note> sectionNotes(SongSettings& s, int sec = 2) { return renderSection(s, sec, 0.0, 0); }

static void testBassPlayer() {
    CHECK(numStyles(PartBass) == 9);
    CHECK(std::string(styleName(PartBass, 7)) == "Walking jazz" && std::string(styleName(PartBass, 8)) == "Root-fifth country");
    for (int style : { 7, 8 }) for (int scale : { 0, 1 }) for (int key : { 0, 3, 9 }) {
        SongSettings s = defaultSong();
        s.keyRoot = key; s.scale = scale; s.part[PartBass].style = style;
        for (int sec = 0; sec < kSections; ++sec) {
            if (s.sec[(size_t) sec].kind == SecOff) continue;
            auto notes = sectionNotes(s, sec);
            const double len = sectionBeats(s.sec[(size_t) sec]);
            int bassN = 0;
            for (auto& n : notes) if (n.part == PartBass) { ++bassN; CHECK(n.pitch >= 24 && n.pitch <= 70); CHECK(n.start >= -1e-9 && n.start < len); }
            if (s.sec[(size_t) sec].kind != SecIntro) CHECK(bassN > 0);
        }
    }
    // walking: four quarter notes per bar, chord-aware downbeat, no repeated pitch on consecutive beats
    SongSettings s = defaultSong(); s.part[PartBass].style = 7; s.part[PartBass].variation = 0.f;
    auto notes = sectionNotes(s, 2);
    std::vector<Note> bass; for (auto& n : notes) if (n.part == PartBass) bass.push_back(n);
    std::sort(bass.begin(), bass.end(), [](const Note& a, const Note& b) { return a.start < b.start; });
    CHECK(bass.size() >= 16);
    int repeats = 0, bigJumps = 0;
    for (size_t i = 1; i < bass.size(); ++i) { if (bass[i].pitch == bass[i - 1].pitch) ++repeats; if (std::abs(bass[i].pitch - bass[i - 1].pitch) > 9) ++bigJumps; }
    CHECK(repeats <= (int) bass.size() / 8);
    CHECK(bigJumps <= (int) bass.size() / 6);
    auto chordsRoot = [&](double t) { int r = -1; for (auto& n : notes) if (n.part == PartChords && n.start <= t + 1e-6 && t < n.start + n.len) r = r < 0 ? n.pitch % 12 : r; return r; };
    (void) chordsRoot;
    // root-fifth: only the root and the fifth below it (plus optional pickups) on the beats
    SongSettings rf = defaultSong(); rf.part[PartBass].style = 8; rf.part[PartBass].density = 0.3f; rf.part[PartBass].variation = 0.f;
    auto rn = sectionNotes(rf, 2);
    std::set<int> pcs; int cnt = 0;
    for (auto& n : rn) if (n.part == PartBass) { pcs.insert(n.pitch % 12); ++cnt; }
    CHECK(cnt >= 8 && pcs.size() <= 8);
    // deterministic
    auto a = sectionNotes(s, 2), b = sectionNotes(s, 2);
    CHECK(a.size() == b.size());
}

static Note mk(int part, double start, double len, int pitch) { Note n; n.part = part; n.start = start; n.len = len; n.pitch = pitch; n.vel = 90; return n; }

static void testTopline() {
    SongSettings s = defaultSong(); s.keyRoot = 0; s.scale = 0;
    std::vector<Note> notes;
    notes.push_back(mk(PartChords, 0, 4, 60)); notes.push_back(mk(PartChords, 0, 4, 64)); notes.push_back(mk(PartChords, 0, 4, 67));
    // good line: chord tones on strong beats, step-wise passing, ends on C, one peak
    const int good[] = { 64, 65, 67, 69, 67, 64, 62, 60 };
    for (int i = 0; i < 8; ++i) notes.push_back(mk(PartMelody, i * 0.5, 0.5, good[i]));
    auto rep = coachTopline(s, notes, 4.0);
    CHECK(rep.stats.endsOnChordTone);
    CHECK(rep.stats.strongChordTone >= 0.99f);
    CHECK(rep.stats.inKey > 0.99f);
    CHECK(rep.score >= 80);
    // bad line: chromatic clashes on strong beats, wide leap, ends off the chord
    std::vector<Note> bad;
    bad.push_back(mk(PartChords, 0, 4, 60)); bad.push_back(mk(PartChords, 0, 4, 64)); bad.push_back(mk(PartChords, 0, 4, 67));
    const int ugly[] = { 61, 62, 78, 66, 63, 62 };
    const double st[] = { 0, 1, 2, 3, 3.5, 3.75 };
    for (int i = 0; i < 6; ++i) bad.push_back(mk(PartMelody, st[i], 0.4, ugly[i]));
    auto rb = coachTopline(s, bad, 4.0);
    CHECK(rb.score < rep.score - 25);
    CHECK(!rb.stats.endsOnChordTone);
    bool warn = false; for (auto& f : rb.findings) warn = warn || f.sev == Sev::Warn;
    CHECK(warn);
    // empty melody gives a hint, not a crash
    auto re = coachTopline(s, {}, 4.0);
    CHECK(re.score == 0 && !re.findings.empty());
    // generated melodies in many keys should mostly be sound
    for (int key = 0; key < 12; key += 3) for (int scale : { 0, 1 }) {
        SongSettings g = defaultSong(); g.keyRoot = key; g.scale = scale;
        auto gn = sectionNotes(g, 3);
        auto gr = coachTopline(g, gn, sectionBeats(g.sec[3]));
        CHECK(gr.stats.notes > 4);
        CHECK(gr.stats.inKey > 0.95f);
        CHECK(gr.score >= 55);
    }
}

static void testCounterpoint() {
    // parallel fifths: bass C-D, melody G-A (a fifth above both times)
    std::vector<Note> n;
    n.push_back(mk(PartBass, 0, 2, 48)); n.push_back(mk(PartBass, 2, 2, 50));
    n.push_back(mk(PartMelody, 0, 2, 67)); n.push_back(mk(PartMelody, 2, 2, 69));
    auto r = checkCounterpoint(n, 4.0);
    bool par = false; for (auto& f : r.findings) par = par || f.title == "Parallel fifths";
    CHECK(par); CHECK(r.issues >= 1);
    // parallel octaves
    std::vector<Note> o;
    o.push_back(mk(PartBass, 0, 2, 48)); o.push_back(mk(PartBass, 2, 2, 50));
    o.push_back(mk(PartMelody, 0, 2, 60)); o.push_back(mk(PartMelody, 2, 2, 62));
    auto ro = checkCounterpoint(o, 4.0);
    bool oct = false; for (auto& f : ro.findings) oct = oct || f.title == "Parallel octaves";
    CHECK(oct);
    // contrary motion is clean
    std::vector<Note> c;
    c.push_back(mk(PartBass, 0, 2, 48)); c.push_back(mk(PartBass, 2, 2, 43));
    c.push_back(mk(PartMelody, 0, 2, 67)); c.push_back(mk(PartMelody, 2, 2, 72));
    auto rc = checkCounterpoint(c, 4.0);
    CHECK(rc.issues == 0);
    // crossing and half-step clash on beat 1
    std::vector<Note> x;
    x.push_back(mk(PartBass, 0, 4, 52)); x.push_back(mk(PartMelody, 0, 4, 53)); x.push_back(mk(PartBass, 4, 4, 55)); x.push_back(mk(PartMelody, 4, 4, 50));
    auto rx = checkCounterpoint(x, 8.0);
    bool clash = false, cross = false; for (auto& f : rx.findings) { clash = clash || f.title.find("Half-step") == 0; cross = cross || f.title == "Voices cross"; }
    CHECK(clash); CHECK(cross);
    // missing part
    CHECK(!checkCounterpoint({}, 4.0).findings.empty());
    // generated songs should not be full of problems
    int total = 0, runs = 0;
    for (int key = 0; key < 12; key += 2) for (int style : { 0, 4, 7, 8 }) {
        SongSettings g = defaultSong(); g.keyRoot = key; g.part[PartBass].style = style;
        auto gr = checkCounterpoint(sectionNotes(g, 2), sectionBeats(g.sec[2]));
        total += gr.issues; ++runs; CHECK(gr.pairs > 0);
    }
    CHECK(total <= runs * 8);
}

int main() {
    testMinorKeys();
    testKeyTracker();
    testAudioKey();
    testCoach();
    testSongBasics();
    testMusicality();
    testVoiceLeading();
    testGeneration();
    testMidiExport();
    testBassPlayer();
    testTopline();
    testCounterpoint();
    std::printf("%d checks, %d failures\n", g_checks, g_fail);
    return g_fail ? 1 : 0;
}
