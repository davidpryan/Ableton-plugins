// Engine tests for Sample Map: analysis, classifier, generator, map layout, similarity, pads, sequencer, MIDI export.
#include "Engine/Classifier.h"
#include "Engine/DrumGen.h"
#include "Engine/Features.h"
#include "Engine/MapLayout.h"
#include "Engine/PadEngine.h"
#include "Engine/Sequencer.h"
#include "Presets.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <vector>

using namespace sm;
static int failures = 0;
#define CHECK(cond, ...) do { if (! (cond)) { ++failures; std::printf("FAIL %s:%d: ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } } while (0)

static bool finiteBuf(const std::vector<float>& v) { for (float x : v) if (! std::isfinite(x)) return false; return true; }

static void testGeneratorAndClassifier()
{
    // Every category renders finite, normalised audio, and the feature classifier recognises most of them.
    const Category cats[] = { Category::Kick, Category::Snare, Category::Clap, Category::ClosedHat, Category::OpenHat,
                              Category::Cymbal, Category::Tom, Category::Perc, Category::Bass808 };
    int total = 0, correct = 0;
    for (Category c : cats)
    {
        int ok = 0;
        std::map<int, int> confusion;
        const int N = 40;
        for (uint32_t seed = 1; seed <= (uint32_t) N; ++seed)
        {
            GenSpec spec; spec.category = c; spec.seed = seed;
            SampleData s = DrumGen::render(spec, 44100.0);
            CHECK(s.frames() > 100, "%s seed %u empty", categoryName(c), seed);
            CHECK(finiteBuf(s.left) && finiteBuf(s.right), "%s seed %u not finite", categoryName(c), seed);
            float pk = 0; for (float v : s.left) pk = std::max(pk, std::fabs(v));
            CHECK(pk > 0.5f && pk <= 0.9f, "%s seed %u peak %f", categoryName(c), seed, pk);
            Features f = analyse(s);
            CHECK(f.valid, "%s seed %u features invalid", categoryName(c), seed);
            Category got = categoryFromFeatures(f);
            // Kick vs 808 and closed vs open hat overlap by design at the edges; count those as near misses.
            const bool near = (c == Category::Bass808 && got == Category::Kick) || (c == Category::Kick && got == Category::Bass808)
                           || (c == Category::OpenHat && (got == Category::ClosedHat || got == Category::Cymbal))
                           || (c == Category::Cymbal && got == Category::OpenHat);
            if (got == c || near) ++ok;
            confusion[(int) got]++;
        }
        std::printf("  %-10s %2d/%d  (", categoryName(c), ok, N);
        for (auto& kv : confusion) std::printf("%s:%d ", categoryName((Category) kv.first), kv.second);
        std::printf(")\n");
        CHECK(ok >= N * 7 / 10, "classifier accuracy for %s only %d/%d", categoryName(c), ok, N);
        total += N; correct += ok;
    }
    CHECK(correct >= total * 85 / 100, "overall classifier accuracy %d/%d", correct, total);

    // Determinism: same seed, same sound; different seed, different sound.
    GenSpec a; a.category = Category::Snare; a.seed = 42;
    auto s1 = DrumGen::render(a), s2 = DrumGen::render(a);
    CHECK(s1.left == s2.left, "generator not deterministic");
    a.seed = 43;
    auto s3 = DrumGen::render(a);
    CHECK(s1.left != s3.left, "different seeds gave the same sound");

    // Variations stay near the base; fitTo moves the kick pitch toward the analysed pitch.
    GenParams base = DrumGen::paramsFor(Category::Kick, 5);
    GenParams v = DrumGen::vary(base, 0.1f, 9);
    CHECK(std::fabs(v.pitch - base.pitch) < 0.2f, "small variation moved too far");
    GenParams lowK; lowK.pitch = 0.0f; GenParams hiK; hiK.pitch = 1.0f;
    auto fLow = analyse(DrumGen::render(Category::Kick, lowK)), fHi = analyse(DrumGen::render(Category::Kick, hiK));
    CHECK(fLow.dominant < fHi.dominant, "kick pitch did not change dominant frequency (%f vs %f)", fLow.dominant, fHi.dominant);
    CHECK(DrumGen::fitTo(Category::Kick, fLow).pitch < DrumGen::fitTo(Category::Kick, fHi).pitch, "fitTo pitch order wrong");
}

static void testNames()
{
    CHECK(categoryFromName("/x/Kicks/BD_hard_01.wav") == Category::Kick, "kick by name");
    CHECK(categoryFromName("C:\\Samples\\Snare 3.wav") == Category::Snare, "snare by name");
    CHECK(categoryFromName("Open Hat 2.aif") == Category::OpenHat, "open hat by name");
    CHECK(categoryFromName("hh_closed.wav") == Category::ClosedHat, "closed hat by name");
    CHECK(categoryFromName("808 long.wav") == Category::Bass808, "808 by name");
    CHECK(categoryFromName("Ride Bell.wav") == Category::Cymbal, "cymbal by name");
    CHECK(categoryFromName("shaker.wav") == Category::Perc, "perc by name");
    CHECK(categoryFromName("thing.wav") == Category::Count, "unknown name");
}

static void testFeaturesBasic()
{
    // Pure sine: tonal, centroid near its frequency. White noise: flat.
    std::vector<float> sine(32000), noise(32000);
    Rng r(3);
    for (int i = 0; i < 32000; ++i)
    {
        sine[(size_t) i] = 0.5f * (float) std::sin(2 * kPi * 1000.0 * i / 32000.0);
        noise[(size_t) i] = (float) r.bipolar() * 0.5f;
    }
    auto fs = analyse(sine.data(), 32000, 32000.0), fn = analyse(noise.data(), 32000, 32000.0);
    CHECK(fs.valid && fn.valid, "features invalid");
    CHECK(std::fabs(fs.centroid - 1000) < 150, "sine centroid %f", fs.centroid);
    CHECK(fs.flatness < 0.05f, "sine flatness %f", fs.flatness);
    CHECK(fn.flatness > 0.5f, "noise flatness %f", fn.flatness);
    // Silence and tiny inputs are rejected safely.
    std::vector<float> zero(1000, 0.0f);
    CHECK(! analyse(zero.data(), 1000, 44100.0).valid, "silence should be invalid");
    CHECK(! analyse(nullptr, 0, 44100.0).valid, "null should be invalid");
    // Sample-rate independence: same sound at 44.1k and 96k gives similar centroid.
    GenSpec sp; sp.category = Category::Snare; sp.seed = 7;
    auto a = analyse(DrumGen::render(sp, 44100.0)), b = analyse(DrumGen::render(sp, 96000.0));
    CHECK(std::fabs(std::log2(a.centroid / b.centroid)) < 0.35, "centroid depends on rate: %f vs %f", a.centroid, b.centroid);
}

static void testLayoutAndSimilarity()
{
    // Build a small library of generated hits; the map should group same-category sounds.
    std::vector<std::array<float, kFeatureDims>> raw;
    std::vector<Category> cats;
    const Category cs[] = { Category::Kick, Category::Snare, Category::ClosedHat, Category::Bass808 };
    for (Category c : cs)
        for (uint32_t s = 1; s <= 25; ++s)
        {
            GenSpec g; g.category = c; g.seed = s * 13;
            raw.push_back(analyse(DrumGen::render(g, 32000.0)).vector());
            cats.push_back(c);
        }
    FeatureSpace fsp; fsp.fit(raw);
    std::vector<std::array<float, kFeatureDims>> rows;
    for (auto& r : raw) rows.push_back(fsp.normalise(r));

    // Nearest neighbours mostly share the category.
    int agree = 0, tot = 0;
    for (int i = 0; i < (int) rows.size(); ++i)
        for (int j : nearest(rows, rows[(size_t) i], 3, i)) { ++tot; if (cats[(size_t) j] == cats[(size_t) i]) ++agree; }
    std::printf("  nearest-neighbour agreement %d/%d\n", agree, tot);
    CHECK(agree >= tot * 8 / 10, "similarity agreement %d/%d", agree, tot);

    LayoutOptions opt; opt.iterations = 300;
    auto pos = layout(rows, opt);
    CHECK(pos.size() == rows.size(), "layout size");
    bool inRange = true;
    for (auto& p : pos) if (! (p.x >= 0 && p.x <= 1 && p.y >= 0 && p.y <= 1)) inRange = false;
    CHECK(inRange, "layout out of [0,1]");
    // Same-category points are closer on the map than different-category points, on average.
    double same = 0, diff = 0; int ns = 0, nd = 0;
    for (size_t i = 0; i < pos.size(); ++i)
        for (size_t j = i + 1; j < pos.size(); ++j)
        {
            const double d = std::hypot(pos[i].x - pos[j].x, pos[i].y - pos[j].y);
            if (cats[i] == cats[j]) { same += d; ++ns; } else { diff += d; ++nd; }
        }
    same /= ns; diff /= nd;
    std::printf("  map distance same %.3f, different %.3f\n", same, diff);
    CHECK(same < diff * 0.6, "map does not group categories (%f vs %f)", same, diff);
    // Deterministic.
    auto pos2 = layout(rows, opt);
    CHECK(pos2.size() == pos.size() && std::fabs(pos2[7].x - pos[7].x) < 1e-6f, "layout not deterministic");
    // Subset path for big libraries.
    LayoutOptions small = opt; small.tsneMaxPoints = 40;
    auto pos3 = layout(rows, small);
    CHECK(pos3.size() == rows.size(), "subset layout size");
    // PCA path and tiny inputs.
    LayoutOptions p = opt; p.tsne = false;
    CHECK(layout(rows, p).size() == rows.size(), "pca layout size");
    std::vector<std::array<float, kFeatureDims>> one(1);
    CHECK(layout(one, opt).size() == 1, "single point layout");
    // Cancel.
    std::atomic<bool> cancel { true };
    CHECK(layout(rows, opt, &cancel).empty(), "cancel ignored");
}

static void testPads()
{
    PadEngine eng;
    eng.prepare(48000.0);
    GenSpec g; g.category = Category::Kick; g.seed = 3;
    SampleData kick = DrumGen::render(g, 44100.0);
    g.category = Category::ClosedHat; SampleData hat = DrumGen::render(g, 44100.0);
    g.category = Category::OpenHat; SampleData ohat = DrumGen::render(g, 44100.0);
    eng.setSample(0, &kick); eng.setSample(3, &hat); eng.setSample(4, &ohat);
    PadParams pp[kNumPads];
    pp[3].choke = 1; pp[4].choke = 1;
    std::vector<float> L(512), R(512);
    PadEvent ev[2] = { { 10, 0, 1.0f }, { 100, 4, 1.0f } };
    std::fill(L.begin(), L.end(), 0.0f); std::fill(R.begin(), R.end(), 0.0f);
    eng.process(L.data(), R.data(), 512, ev, 2, pp);
    CHECK(finiteBuf(L) && finiteBuf(R), "pad output not finite");
    float pre = 0; for (int i = 0; i < 10; ++i) pre = std::max(pre, std::fabs(L[(size_t) i]));
    CHECK(pre == 0.0f, "sound before the event offset");
    float pk = 0; for (float v : L) pk = std::max(pk, std::fabs(v));
    CHECK(pk > 0.1f, "pads silent (%f)", pk);
    CHECK(eng.takePadPeak(0) > 0.1f, "pad peak meter");
    // Choke: the closed hat cuts the open hat.
    PadEvent ch = { 0, 3, 1.0f };
    for (int b = 0; b < 4; ++b) { std::fill(L.begin(), L.end(), 0.f); std::fill(R.begin(), R.end(), 0.f); eng.process(L.data(), R.data(), 512, b == 0 ? &ch : nullptr, b == 0 ? 1 : 0, pp); }
    eng.takePadPeak(4);
    std::fill(L.begin(), L.end(), 0.f); eng.process(L.data(), R.data(), 512, nullptr, 0, pp);
    CHECK(eng.takePadPeak(4) < 1e-6f, "choke group did not cut the open hat");

    // Tune up an octave halves the length; reverse and filter stay finite; mute is silent.
    auto lengthOf = [&] (PadParams p) {
        PadEngine e; e.prepare(48000.0); e.setSample(0, &kick);
        PadParams arr[kNumPads]; arr[0] = p;
        PadEvent t { 0, 0, 1.0f }; int n = 0, lastNonZero = 0;
        for (int b = 0; b < 400; ++b)
        {
            std::vector<float> l(256, 0.f), r(256, 0.f);
            e.process(l.data(), r.data(), 256, b == 0 ? &t : nullptr, b == 0 ? 1 : 0, arr);
            for (int i = 0; i < 256; ++i) { if (std::fabs(l[(size_t) i]) > 1e-6f) lastNonZero = n + i; }
            CHECK(finiteBuf(l) && finiteBuf(r), "non-finite with tune %f", p.tune);
            n += 256;
            if (! e.anyVoiceActive()) break;
        }
        return lastNonZero;
    };
    PadParams base; const int l0 = lengthOf(base);
    PadParams up; up.tune = 12; const int l1 = lengthOf(up);
    CHECK(std::abs(l1 * 2 - l0) < l0 / 10, "octave up length %d vs %d", l1, l0);
    PadParams shortD; shortD.decay = 0.1f; CHECK(lengthOf(shortD) < l0, "decay did not shorten");
    PadParams rev; rev.reverse = true; rev.filter = -0.6f; lengthOf(rev);
    PadParams hp; hp.filter = 0.8f; hp.start = 0.3f; lengthOf(hp);
    PadParams m; m.mute = true; CHECK(lengthOf(m) == 0, "muted pad played");

    // Swapping a sample while playing fades the old voice out quickly.
    PadEngine e2; e2.prepare(48000.0); e2.setSample(0, &kick);
    PadParams arr[kNumPads];
    PadEvent t { 0, 0, 1.0f };
    std::vector<float> l(256, 0.f), r(256, 0.f);
    e2.process(l.data(), r.data(), 256, &t, 1, arr);
    e2.setSample(0, &hat);
    std::fill(l.begin(), l.end(), 0.f); e2.process(l.data(), r.data(), 256, nullptr, 0, arr);
    CHECK(! e2.anyVoiceActive(), "voice kept playing a swapped-out sample");

    // Preview voice.
    PadEngine e3; e3.prepare(48000.0); e3.setPreview(&hat);
    PadEvent pv { 0, -1, 1.0f };
    std::fill(l.begin(), l.end(), 0.f); e3.process(l.data(), r.data(), 256, &pv, 1, arr);
    float ppk = 0; for (float v : l) ppk = std::max(ppk, std::fabs(v));
    CHECK(ppk > 0.05f, "preview silent");
    // Empty pads and null preview are safe.
    PadEngine e4; e4.prepare(44100.0);
    PadEvent all[3] = { { 0, 0, 1 }, { 0, 7, 1 }, { 5, -1, 1 } };
    e4.process(l.data(), r.data(), 256, all, 3, arr);
    CHECK(finiteBuf(l), "empty pads");
}

static void testSequencer()
{
    Pattern p; p.clear();
    p.setLane(0, "X...X...X...X...");
    p.setLane(1, "....x.......x...");
    CHECK(p.laneString(0).substr(0, 16) == "X...X...X...X...", "lane string round trip");
    Sequencer seq; seq.prepare(48000.0);
    std::vector<Sequencer::Trigger> out;
    // One bar at 120 bpm = 2 s = 96000 samples, in 512-sample blocks.
    int kicks = 0, snares = 0; std::vector<long long> kickTimes;
    double ppq = 0; long long sampleNow = 0;
    for (int b = 0; b < 187; ++b)
    {
        seq.process(ppq, 120.0, 512, p, StepRate::Sixteenth, 0.0f, out);
        for (auto& t : out) { if (t.pad == 0) { ++kicks; kickTimes.push_back(sampleNow + t.offset); } if (t.pad == 1) ++snares; }
        ppq += 512 * 120.0 / 60.0 / 48000.0; sampleNow += 512;
    }
    CHECK(kicks == 4 && snares == 2, "one bar: %d kicks %d snares", kicks, snares);
    if (kickTimes.size() == 4)
        CHECK(std::llabs(kickTimes[1] - 24000) <= 1 && std::llabs(kickTimes[3] - 72000) <= 1, "kick timing %lld %lld", kickTimes[1], kickTimes[3]);

    // Swing delays odd steps.
    Pattern h; h.clear(); h.setLane(2, "xxxxxxxxxxxxxxxx");
    Sequencer s2; s2.prepare(48000.0);
    s2.process(0.0, 120.0, 12000, h, StepRate::Sixteenth, 1.0f, out);  // 0.5 beats: steps 0 and 1 (swung to 0.375)
    CHECK(out.size() == 2 && out[1].offset == 9000, "swing offset %d", out.size() > 1 ? out[1].offset : -1);

    // Loop: host jumps back to 0, the first step plays again exactly once.
    Sequencer s3; s3.prepare(48000.0);
    s3.process(3.9, 120.0, 4800, p, StepRate::Sixteenth, 0.0f, out); // 3.9 .. 4.0
    s3.process(0.0, 120.0, 512, p, StepRate::Sixteenth, 0.0f, out);
    int k0 = 0; for (auto& t : out) if (t.pad == 0 && t.offset == 0) ++k0;
    CHECK(k0 == 1, "loop restart kick count %d", k0);

    // Pattern length 12 wraps.
    Pattern w; w.clear(); w.length.store(12); w.vel[0][0].store(100);
    Sequencer s4; s4.prepare(48000.0);
    int hits = 0; double q = 0;
    for (int b = 0; b < 200; ++b) { s4.process(q, 120.0, 480, w, StepRate::Sixteenth, 0, out); hits += (int) out.size(); q += 480 * 2.0 / 48000.0; }
    // 200*480 samples = 2 s = 4 beats = 16 steps -> step 0 at 0 and 12.
    CHECK(hits == 2, "length-12 wrap hits %d", hits);

    // Internal clock advances.
    Sequencer s5; s5.prepare(48000.0); int ih = 0;
    for (int b = 0; b < 99; ++b) { s5.processInternal(120.0, 960, p, StepRate::Sixteenth, 0, out); ih += (int) out.size(); }
    CHECK(ih == 6, "internal clock one bar hits %d", ih);

    // Lane mute.
    bool mute[kNumPads] = { true };
    Sequencer s6; s6.prepare(48000.0); s6.process(0.0, 120.0, 96000, p, StepRate::Sixteenth, 0, out, mute);
    for (auto& t : out) CHECK(t.pad != 0, "muted lane played");

    // MIDI file is well formed.
    auto mid = patternToMidiFile(p, StepRate::Sixteenth, 0.0f, 2);
    CHECK(mid.size() > 30 && mid[0] == 'M' && mid[1] == 'T' && mid[14] == 'M', "midi header");
    int noteOns = 0; for (size_t i = 0; i + 2 < mid.size(); ++i) if (mid[i] == 0x99 && mid[i + 1] >= 36 && mid[i + 1] < 44) ++noteOns;
    CHECK(noteOns == 12, "midi note-ons %d", noteOns);

    // Generator: kicks land on beat 1 in every style; locked lanes are untouched.
    Category cats[kNumPads] = { Category::Kick, Category::Snare, Category::Clap, Category::ClosedHat, Category::OpenHat, Category::Tom, Category::Perc, Category::Cymbal };
    for (int st = 0; st < (int) PatternStyle::Count - 1; ++st)
    {
        Pattern g; g.clear();
        bool locked[kNumPads] = {}; locked[5] = true; g.vel[5][3].store(77);
        generatePattern(g, (PatternStyle) st, cats, 11, locked);
        CHECK(g.vel[0][0].load() > 0, "%s: no kick on 1", patternStyleName((PatternStyle) st));
        CHECK(g.vel[5][3].load() == 77, "locked lane changed");
    }
    Pattern one; one.clear(); generatePattern(one, PatternStyle::House, cats, 1, nullptr, 3);
    for (int l = 0; l < kNumPads; ++l) if (l != 3) for (int s = 0; s < kMaxSteps; ++s) CHECK(one.vel[l][s].load() == 0, "single-lane generate touched lane %d", l);
}

static void testPresets()
{
    const auto& kits = factoryKits();
    CHECK(kits.size() >= 10, "only %d factory kits", (int) kits.size());
    for (auto& k : kits)
    {
        CHECK(! k.name.empty(), "kit without a name");
        for (int pad = 0; pad < kNumPads; ++pad)
        {
            CHECK(k.lanes[(size_t) pad].size() >= 16, "%s lane %d too short", k.name.c_str(), pad);
            auto s = DrumGen::render(k.pads[(size_t) pad], 48000.0);
            CHECK(s.frames() > 0 && finiteBuf(s.left), "%s pad %d render", k.name.c_str(), pad);
        }
        CHECK(k.lanes[0].find_first_not_of('.') != std::string::npos, "%s has an empty kick lane", k.name.c_str());
    }
}

int main()
{
    std::printf("Generator and classifier\n"); testGeneratorAndClassifier();
    std::printf("File-name hints\n"); testNames();
    std::printf("Features\n"); testFeaturesBasic();
    std::printf("Map layout and similarity\n"); testLayoutAndSimilarity();
    std::printf("Pads\n"); testPads();
    std::printf("Sequencer\n"); testSequencer();
    std::printf("Presets\n"); testPresets();
    if (failures) { std::printf("%d check(s) failed\n", failures); return 1; }
    std::printf("All engine tests passed\n");
    return 0;
}
