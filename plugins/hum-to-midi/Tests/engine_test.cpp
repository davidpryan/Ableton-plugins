// Hum to MIDI - engine tests (no JUCE). Run: engine_test
#include "Engine/HumEngine.h"
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <limits>
#include <string>

using namespace hm;

static int failures = 0, checks = 0;
#define CHECK(cond, ...) do { ++checks; if (!(cond)) { ++failures; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static constexpr double kPi = 3.14159265358979323846;

// Voice-like tone: harmonics with falling amplitude, optional vibrato, small breath noise.
struct ToneSpec { float midi; double seconds; float amp = 0.3f; float vibSemis = 0.f; float vibHz = 5.5f; };

static void appendTone(std::vector<float>& buf, double sr, const ToneSpec& t, double& phase, uint32_t& seed)
{
    const int n = (int) (t.seconds * sr);
    for (int i = 0; i < n; ++i) {
        const double time = i / sr;
        const double m = t.midi + t.vibSemis * std::sin(2 * kPi * t.vibHz * time);
        const double f = 440.0 * std::pow(2.0, (m - 69.0) / 12.0);
        phase += 2 * kPi * f / sr;
        double s = 0;
        for (int k = 1; k <= 6; ++k) s += std::sin(k * phase) / (k * 1.3);
        seed = seed * 1664525u + 1013904223u;
        const double noise = ((seed >> 8) & 0xffff) / 32768.0 - 1.0;
        // 8 ms fade in/out so tones start like a voice does
        const double env = std::min(1.0, std::min(time, t.seconds - time) / 0.008);
        buf.push_back((float) (t.amp * env * (0.6 * s + 0.01 * noise)));
    }
}

static void appendSilence(std::vector<float>& buf, double sr, double seconds)
{
    buf.insert(buf.end(), (size_t) (seconds * sr), 0.f);
}

struct Run {
    EventList events;           // offsets converted to absolute sample positions
    std::vector<VisFrame> vis;
};

static Run runEngine(HumEngine& eng, const std::vector<float>& in, int block = 256, bool randomBlocks = false)
{
    Run r;
    EventList ev;
    size_t pos = 0;
    uint32_t seed = 7;
    while (pos < in.size()) {
        int b = block;
        if (randomBlocks) { seed = seed * 1664525u + 1013904223u; b = 1 + (int) ((seed >> 8) % 1024); }
        const int n = (int) std::min<size_t>((size_t) b, in.size() - pos);
        ev.clear();
        eng.process(in.data() + pos, n, ev, &r.vis);
        for (auto e : ev) {
            CHECK(e.offset >= 0 && e.offset < n, "offset %d outside block of %d", e.offset, n);
            e.offset += (int) pos;
            r.events.push_back(e);
        }
        pos += (size_t) n;
    }
    return r;
}

static std::vector<int> noteOns(const EventList& ev)
{
    std::vector<int> r;
    for (const auto& e : ev) if (e.type == Event::NoteOn) r.push_back(e.data1);
    return r;
}

static std::string join(const std::vector<int>& v)
{
    std::string s;
    for (int x : v) { s += std::to_string(x); s += ' '; }
    return s;
}

static bool balanced(const EventList& ev)
{
    std::array<int, 128> held {};
    for (const auto& e : ev) {
        if (e.type == Event::NoteOn) ++held[(size_t) e.data1];
        if (e.type == Event::NoteOff) --held[(size_t) e.data1];
        if (held[(size_t) e.data1] < 0 || held[(size_t) e.data1] > 1) return false;
    }
    for (int h : held) if (h != 0) return false;
    return true;
}

static HumEngine makeEngine(double sr, EngineSettings s = {})
{
    HumEngine e;
    e.setSettings(s);
    e.prepare(sr, 1024);
    e.setSettings(s);
    return e;
}

static void testPitchAccuracy()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 }) {
        for (int range = 0; range < 3; ++range) {
            PitchTracker pt;
            pt.prepare(sr);
            pt.setRange(range);
            const float lo = range == 0 ? 40.f : range == 1 ? 45.f : 55.f;
            const float hi = range == 0 ? 76.f : range == 1 ? 84.f : 96.f;
            for (float m = lo; m <= hi; m += 7.f) {
                std::vector<float> buf;
                double ph = 0; uint32_t seed = 1;
                appendTone(buf, sr, { m, 0.4 }, ph, seed);
                std::vector<PitchTracker::Frame> fr;
                pt.reset();
                pt.process(buf.data(), (int) buf.size(), fr);
                int voiced = 0, good = 0, considered = 0;
                for (size_t i = fr.size() / 3; i < fr.size() * 9 / 10; ++i) {
                    ++considered;
                    if (!fr[i].voiced) continue;
                    ++voiced;
                    if (std::abs(fr[i].midi - m) < 0.15f) ++good;
                }
                CHECK(considered > 0 && voiced >= considered * 9 / 10, "sr %.0f range %d note %.0f: only %d/%d voiced", sr, range, m, voiced, considered);
                CHECK(good >= voiced * 95 / 100 && voiced > 0, "sr %.0f range %d note %.0f: %d/%d frames within 15 cents", sr, range, m, good, voiced);
            }
        }
    }
}

static void testMelody()
{
    const double sr = 48000;
    EngineSettings s;
    auto eng = makeEngine(sr, s);
    std::vector<float> in; double ph = 0; uint32_t seed = 3;
    appendSilence(in, sr, 0.2);
    for (float m : { 60.f, 64.f, 67.f, 72.f, 55.f }) { appendTone(in, sr, { m, 0.35 }, ph, seed); appendSilence(in, sr, 0.15); }
    auto r = runEngine(eng, in);
    auto ons = noteOns(r.events);
    CHECK(join(ons) == "60 64 67 72 55 ", "melody notes: %s", join(ons).c_str());
    CHECK(balanced(r.events), "melody: unbalanced note on/off");
    // latency: first note-on within 70 ms of the tone starting
    for (const auto& e : r.events) if (e.type == Event::NoteOn) {
        const double lat = (e.offset - 0.2 * sr) / sr;
        CHECK(lat > 0 && lat < 0.07, "first note latency %.1f ms", lat * 1000);
        break;
    }
}

static void testLegato()
{
    const double sr = 44100;
    auto eng = makeEngine(sr);
    std::vector<float> in; double ph = 0;
    appendSilence(in, sr, 0.1);
    // continuous phase, no gaps between notes
    for (float m : { 62.f, 65.f, 69.f, 65.f }) {
        std::vector<float> t;
        const int n = (int) (0.3 * sr);
        for (int i = 0; i < n; ++i) {
            const double f = 440.0 * std::pow(2.0, (m - 69.0) / 12.0);
            ph += 2 * kPi * f / sr;
            double v = 0; for (int k = 1; k <= 5; ++k) v += std::sin(k * ph) / k;
            in.push_back((float) (0.2 * v));
        }
    }
    appendSilence(in, sr, 0.2);
    auto r = runEngine(eng, in);
    auto ons = noteOns(r.events);
    CHECK(join(ons) == "62 65 69 65 ", "legato notes: %s", join(ons).c_str());
    CHECK(balanced(r.events), "legato: unbalanced");
}

static void testScaleLockAndTranspose()
{
    const double sr = 48000;
    EngineSettings s;
    s.notes.scale = Scale::Major;   // C major
    s.notes.key = 0;
    auto eng = makeEngine(sr, s);
    std::vector<float> in; double ph = 0; uint32_t seed = 9;
    appendTone(in, sr, { 61.3f, 0.3 }, ph, seed);   // C#+30c -> D
    appendSilence(in, sr, 0.15);
    appendTone(in, sr, { 65.8f, 0.3 }, ph, seed);   // F#-20c -> G (F is 0.8 away, G 1.2... nearest in scale is F)
    appendSilence(in, sr, 0.15);
    appendTone(in, sr, { 70.4f, 0.3 }, ph, seed);   // A#+40c -> B
    appendSilence(in, sr, 0.15);
    auto r = runEngine(eng, in);
    auto ons = noteOns(r.events);
    CHECK(join(ons) == "62 65 71 ", "C major lock: %s", join(ons).c_str());
    for (int n : ons) CHECK(inScale(n, 0, Scale::Major), "note %d not in C major", n);

    s.notes.scale = Scale::MinorPentatonic; s.notes.key = 9; s.notes.transpose = 12;   // A minor pentatonic, +1 octave
    auto e2 = makeEngine(sr, s);
    std::vector<float> in2; ph = 0;
    for (float m : { 57.f, 59.f, 62.f, 64.2f }) { appendTone(in2, sr, { m, 0.3 }, ph, seed); appendSilence(in2, sr, 0.15); }
    auto r2 = runEngine(e2, in2);
    auto ons2 = noteOns(r2.events);
    CHECK(join(ons2) == "69 72 74 76 ", "A minor pent +12: %s", join(ons2).c_str());
}

static void testVibratoAndBend()
{
    const double sr = 44100;
    EngineSettings s;
    s.notes.stability = 0.5f;
    auto eng = makeEngine(sr, s);
    std::vector<float> in; double ph = 0; uint32_t seed = 11;
    appendTone(in, sr, { 64.f, 1.2, 0.3f, 0.45f, 5.5f }, ph, seed);
    appendSilence(in, sr, 0.2);
    auto r = runEngine(eng, in);
    CHECK(noteOns(r.events).size() == 1, "vibrato should hold one note, got %s", join(noteOns(r.events)).c_str());

    s.notes.bend = true; s.notes.bendRange = 2;
    auto e2 = makeEngine(sr, s);
    auto r2 = runEngine(e2, in);
    int bends = 0, lo = 16383, hi = 0;
    for (const auto& e : r2.events) if (e.type == Event::PitchBend) { ++bends; lo = std::min(lo, e.data2); hi = std::max(hi, e.data2); }
    CHECK(bends > 20, "expected pitch-bend stream, got %d", bends);
    // +-0.45 semitone over a 2 semitone range is about +-1840 around 8192
    CHECK(lo > 8192 - 2600 && lo < 8192 - 1000, "bend low %d", lo);
    CHECK(hi < 8192 + 2600 && hi > 8192 + 1000, "bend high %d", hi);
}

static void testChordAndCc()
{
    const double sr = 48000;
    EngineSettings s;
    s.notes.scale = Scale::Major; s.notes.chord = ChordType::Triad; s.notes.cc = true; s.notes.ccNumber = 74;
    auto eng = makeEngine(sr, s);
    std::vector<float> in; double ph = 0; uint32_t seed = 13;
    appendTone(in, sr, { 64.f, 0.4 }, ph, seed);
    appendSilence(in, sr, 0.2);
    auto r = runEngine(eng, in);
    CHECK(join(noteOns(r.events)) == "64 67 71 ", "E triad in C major: %s", join(noteOns(r.events)).c_str());
    CHECK(balanced(r.events), "chord: unbalanced");
    int ccs = 0, maxv = 0, lastv = -1;
    for (const auto& e : r.events) if (e.type == Event::CC) { CHECK(e.data1 == 74, "cc number %d", e.data1); ++ccs; maxv = std::max(maxv, e.data2); lastv = e.data2; }
    CHECK(ccs > 3 && maxv > 60 && lastv == 0, "cc stream: %d events, max %d, last %d", ccs, maxv, lastv);
}

static void testSilenceAndNoise()
{
    const double sr = 44100;
    auto eng = makeEngine(sr);
    std::vector<float> in(sr * 1, 0.f);
    uint32_t seed = 1;
    for (int i = 0; i < (int) sr; ++i) { seed = seed * 1664525u + 1013904223u; in.push_back(0.0015f * (((seed >> 8) & 0xffff) / 32768.f - 1.f)); }  // below gate
    auto r = runEngine(eng, in);
    CHECK(r.events.empty(), "silence / quiet noise produced %d events", (int) r.events.size());

    std::vector<float> loud;
    for (int i = 0; i < (int) sr; ++i) { seed = seed * 1664525u + 1013904223u; loud.push_back(0.2f * (((seed >> 8) & 0xffff) / 32768.f - 1.f)); }
    auto r2 = runEngine(eng, loud);
    CHECK(noteOns(r2.events).size() <= 1, "loud white noise produced %d notes", (int) noteOns(r2.events).size());
}

static void testSyllableRetrigger()
{
    const double sr = 48000;
    auto eng = makeEngine(sr);
    // "da da da" on one pitch: the level dips 18 dB for 30 ms (shorter than release) between syllables
    std::vector<float> in; double ph = 0;
    for (int syl = 0; syl < 3; ++syl) {
        const int n = (int) (0.25 * sr);
        for (int i = 0; i < n; ++i) {
            const double t = i / sr;
            double env = 1.0;
            if (t > 0.22) env = 0.12;   // dip at the end of each syllable
            const double f = 220.0;
            ph += 2 * kPi * f / sr;
            double v = 0; for (int k = 1; k <= 5; ++k) v += std::sin(k * ph) / k;
            in.push_back((float) (0.25 * env * v));
        }
    }
    appendSilence(in, sr, 0.2);
    auto r = runEngine(eng, in);
    CHECK(noteOns(r.events).size() == 3, "syllables: expected 3 notes, got %s", join(noteOns(r.events)).c_str());
    CHECK(balanced(r.events), "syllables: unbalanced");
}

static void testBeatboxClassify()
{
    for (double sr : { 44100.0, 48000.0, 96000.0 }) {
        Beatbox bb;
        bb.prepare(sr);
        int correct = 0, total = 0;
        for (int cls = 0; cls < 3; ++cls) {
            for (uint32_t seed = 2; seed < 12; ++seed) {
                std::vector<float> ref;
                Beatbox::makeReference(cls, sr, ref, seed);
                // scale level and add a little offset noise so it's not identical to the prototype
                for (auto& v : ref) v *= 0.5f + 0.05f * (float) seed;
                const int got = bb.classify(bb.extract(ref.data(), bb.windowSize()));
                ++total; if (got == cls) ++correct;
            }
        }
        CHECK(correct == total, "sr %.0f reference classification %d/%d", sr, correct, total);
    }
}

static void testBeatboxRealtime()
{
    const double sr = 44100;
    EngineSettings s;
    s.mode = Mode::Beatbox;
    auto eng = makeEngine(sr, s);
    std::vector<float> in;
    appendSilence(in, sr, 0.3);
    const int pattern[] = { 0, 2, 1, 2, 0, 0, 1, 2 };
    for (int i = 0; i < 8; ++i) {
        std::vector<float> ref;
        Beatbox::makeReference(pattern[i], sr, ref, (uint32_t) (i + 20));
        ref.resize((size_t) (0.2 * sr));
        in.insert(in.end(), ref.begin(), ref.end());
        appendSilence(in, sr, 0.05);
    }
    appendSilence(in, sr, 0.3);
    auto r = runEngine(eng, in);
    auto ons = noteOns(r.events);
    CHECK(join(ons) == "36 42 38 42 36 36 38 42 ", "beatbox pattern: %s", join(ons).c_str());
    CHECK(balanced(r.events), "beatbox: unbalanced");
    // latency under 20 ms
    for (const auto& e : r.events) if (e.type == Event::NoteOn) {
        const double lat = (e.offset - 0.3 * sr) / sr;
        CHECK(lat >= 0 && lat < 0.02, "beatbox latency %.1f ms", lat * 1000);
        break;
    }
}

static void testTraining()
{
    const double sr = 48000;
    EngineSettings s;
    s.mode = Mode::Beatbox;
    auto eng = makeEngine(sr, s);
    // A tongue click: 2.5 kHz tone burst, very short
    auto click = [sr](uint32_t seed) {
        std::vector<float> v((size_t) (0.15 * sr), 0.f);
        for (int i = 0; i < (int) (0.02 * sr); ++i) {
            const double t = i / sr;
            v[(size_t) i] = (float) (0.4 * std::sin(2 * kPi * (2500 + seed * 20) * t) * std::exp(-t / 0.006));
        }
        return v;
    };
    CHECK(!eng.beatbox().model(3).enabled(), "Perc should start untrained");
    eng.armTraining(3);
    std::vector<float> in;
    for (uint32_t k = 0; k < 5; ++k) { auto c = click(k); in.insert(in.end(), c.begin(), c.end()); }
    auto r = runEngine(eng, in);
    CHECK(eng.beatbox().exampleCount(3) == 5, "training stored %d examples", eng.beatbox().exampleCount(3));
    eng.armTraining(-1);
    int asPerc = 0;
    for (uint32_t k = 10; k < 16; ++k) {
        auto c = click(k);
        if (eng.beatbox().classify(eng.beatbox().extract(c.data(), eng.beatbox().windowSize())) == 3) ++asPerc;
    }
    CHECK(asPerc == 6, "trained click recognised %d/6", asPerc);
    // the defaults still work after training another class
    std::vector<float> kick; Beatbox::makeReference(0, sr, kick, 99);
    CHECK(eng.beatbox().classify(eng.beatbox().extract(kick.data(), eng.beatbox().windowSize())) == 0, "kick after training");
    eng.beatbox().clearClass(3);
    CHECK(!eng.beatbox().model(3).enabled(), "Perc cleared");
}

static void testBothMode()
{
    const double sr = 48000;
    EngineSettings s;
    s.mode = Mode::Both;
    auto eng = makeEngine(sr, s);
    std::vector<float> in; double ph = 0; uint32_t seed = 17;
    appendSilence(in, sr, 0.2);
    appendTone(in, sr, { 67.f, 0.4 }, ph, seed);     // sung note
    appendSilence(in, sr, 0.2);
    for (int cls : { 2, 0, 1 }) {   // hat, kick and snare between phrases
        std::vector<float> d; Beatbox::makeReference(cls, sr, d, 5); d.resize((size_t) (0.2 * sr));
        in.insert(in.end(), d.begin(), d.end());
    }
    appendSilence(in, sr, 0.2);
    appendTone(in, sr, { 64.f, 0.4 }, ph, seed);
    appendSilence(in, sr, 0.2);
    auto r = runEngine(eng, in);
    auto ons = noteOns(r.events);
    CHECK(join(ons) == "67 42 36 38 64 ", "both mode: %s", join(ons).c_str());
}

static void testMidiFile()
{
    MidiCapture cap;
    cap.add({ Event::NoteOn, 0, 1, 60, 100 }, 4.5);
    cap.add({ Event::PitchBend, 0, 1, 0, 9000 }, 4.75);
    cap.add({ Event::NoteOff, 0, 1, 60, 0 }, 5.0);
    cap.add({ Event::NoteOn, 0, 1, 62, 90 }, 5.0);
    cap.add({ Event::NoteOff, 0, 1, 99, 0 }, 5.1);   // never started: ignored
    CHECK(cap.noteCount() == 2, "note count %d", cap.noteCount());
    auto f = cap.toMidiFile(100.0, true);
    CHECK(f.size() > 22 && f[0] == 'M' && f[1] == 'T' && f[2] == 'h' && f[3] == 'd', "MThd header");
    CHECK(f[12] == (960 >> 8) && f[13] == (960 & 0xff), "ppq");
    const uint32_t len = (uint32_t) f[18] << 24 | (uint32_t) f[19] << 16 | (uint32_t) f[20] << 8 | f[21];
    CHECK(len == f.size() - 22, "track length %u vs %zu", len, f.size() - 22);
    // Walk events: first note-on should be at 0.5 beats after bar start = 480 ticks
    size_t p = 22; uint32_t tick = 0; int foundOn = 0; uint32_t firstOnTick = 0; int noteOffs = 0;
    while (p < f.size()) {
        uint32_t d = 0; uint8_t c;
        do { c = f[p++]; d = (d << 7) | (c & 0x7f); } while (c & 0x80);
        tick += d;
        const uint8_t st = f[p++];
        if (st == 0xFF) { const uint8_t type = f[p++]; const uint8_t l = f[p++]; p += l; if (type == 0x2F) break; continue; }
        if ((st & 0xF0) == 0x90) { if (!foundOn) firstOnTick = tick; ++foundOn; }
        if ((st & 0xF0) == 0x80) ++noteOffs;
        p += 2;
    }
    CHECK(foundOn == 2 && firstOnTick == 480, "note-ons %d, first at tick %u", foundOn, firstOnTick);
    CHECK(noteOffs == 2, "dangling note closed: %d offs", noteOffs);
    auto f2 = cap.toMidiFile(120.0, false);
    // unaligned: the first note-on directly follows the meta events with delta 0
    const uint8_t pat[] = { 0x00, 0x90, 60, 100 };
    CHECK(std::search(f2.begin(), f2.end(), pat, pat + 4) != f2.end(), "unaligned clip starts on the first note");
}

static void testFuzz()
{
    for (int mode = 0; mode < 3; ++mode) {
        EngineSettings s;
        s.mode = (Mode) mode;
        s.notes.bend = true; s.notes.cc = true; s.notes.chord = ChordType::Seventh; s.notes.transpose = 24;
        s.notes.scale = Scale::Blues;
        auto eng = makeEngine(44100, s);
        std::vector<float> in;
        uint32_t seed = 42 + (uint32_t) mode;
        for (int i = 0; i < 44100 * 3; ++i) {
            seed = seed * 1664525u + 1013904223u;
            float v = (((seed >> 8) & 0xffff) / 32768.f - 1.f) * ((i / 4410) % 3 == 0 ? 1.0f : 0.05f);
            if (i % 9973 == 0) v = std::numeric_limits<float>::quiet_NaN();
            if (i % 13331 == 0) v = std::numeric_limits<float>::infinity();
            if (i % 17011 == 0) v = 1e6f;
            in.push_back(v);
        }
        // also some loud singing with a huge transpose
        double ph = 0; uint32_t sd = 1;
        appendTone(in, 44100, { 100.f, 0.3, 0.9f, 2.f }, ph, sd);
        auto r = runEngine(eng, in, 256, true);
        EventList tail;
        eng.reset(tail);
        for (auto& e : tail) r.events.push_back(e);
        for (const auto& e : r.events) {
            CHECK(e.channel >= 1 && e.channel <= 16, "channel");
            CHECK(e.data1 >= 0 && e.data1 <= 127, "data1 %d", e.data1);
            CHECK(e.data2 >= 0 && e.data2 <= 16383, "data2 %d", e.data2);
        }
        CHECK(balanced(r.events), "fuzz mode %d: unbalanced notes after reset", mode);
    }
}

static void testScaleHelpers()
{
    CHECK(quantizeToScale(61.0f, 0, Scale::Major) == 60, "tie goes down");
    CHECK(quantizeToScale(66.6f, 0, Scale::Major) == 67, "F#+60c -> G");
    CHECK(quantizeToScale(63.4f, 2, Scale::Dorian) == 64, "D dorian E");
    CHECK(scaleStep(60, 2, 0, Scale::Major) == 64, "C + 2 steps = E");
    CHECK(scaleStep(69, 2, 9, Scale::Minor) == 72, "A minor third");
    for (int s = 0; s < (int) Scale::NumScales; ++s)
        for (int k = 0; k < 12; ++k)
            for (float m = 30; m < 100; m += 0.37f)
                CHECK(inScale(quantizeToScale(m, k, (Scale) s), k, (Scale) s), "quantize out of scale");
}

int main()
{
    testScaleHelpers();
    testPitchAccuracy();
    testMelody();
    testLegato();
    testScaleLockAndTranspose();
    testVibratoAndBend();
    testChordAndCc();
    testSilenceAndNoise();
    testSyllableRetrigger();
    testBeatboxClassify();
    testBeatboxRealtime();
    testTraining();
    testBothMode();
    testMidiFile();
    testFuzz();
    std::printf("%d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
