// Seed Synth engine tests (no JUCE): sound, garden, matching, presets, CPU.
#include "Engine/Garden.h"
#include "Engine/Matcher.h"
#include "Engine/SynthEngine.h"
#include "Presets.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>

using namespace seed;

static int failures = 0;
#define CHECK(cond, ...)                                              \
    do {                                                              \
        if (!(cond)) { ++failures; std::printf("FAIL %s:%d  ", __FILE__, __LINE__); std::printf(__VA_ARGS__); std::printf("\n"); } \
    } while (0)

static void renderStereo(SynthEngine& e, int n, std::vector<float>& L, std::vector<float>& R)
{
    L.assign((size_t) n, 0); R.assign((size_t) n, 0);
    for (int pos = 0; pos < n; pos += 256)
    {
        const int k = std::min(256, n - pos);
        e.render(L.data() + pos, R.data() + pos, k);
    }
}

static float rms(const std::vector<float>& x, size_t a = 0, size_t b = 0)
{
    if (b == 0 || b > x.size()) b = x.size();
    double s = 0;
    for (size_t i = a; i < b; ++i) s += (double) x[i] * x[i];
    return b > a ? (float) std::sqrt(s / (double) (b - a)) : 0.0f;
}

static bool allFinite(const std::vector<float>& x, float limit = 1.001f)
{
    for (float v : x) if (!std::isfinite(v) || std::fabs(v) > limit) return false;
    return true;
}

static float pitchOf(const std::vector<float>& x, double sr)
{
    return detectPitchMidi(x.data(), (int) x.size(), sr);
}

static void testGeneTable()
{
    for (int i = 0; i < NumGenes; ++i)
    {
        const auto& gi = geneInfo(i);
        CHECK(gi.def >= 0 && gi.def <= 1, "gene %d default out of range", i);
        for (int j = i + 1; j < NumGenes; ++j) CHECK(std::string(gi.id) != geneInfo(j).id, "duplicate gene id %s", gi.id);
        CHECK(!geneText(i, 0.3f, true).empty(), "gene %d has no text", i);
    }
    CHECK(map::oscSemitones(0.4286f, true) == 0.0f, "tonal centre is not 0 st");
    CHECK(map::oscSemitones(0.7857f, true) == 12.0f, "tonal +12 step");
    CHECK(std::fabs(map::oscSemitones(0.5f, false)) < 1e-4f, "atonal centre is not 0 st");
}

static void testPitchAndSilence()
{
    SynthEngine e;
    e.prepare(48000, 512);
    Genome g = defaultGenome();
    g[Osc1Wave] = 0.0f; g[Osc2Level] = 0.0f; g[Osc1Pitch] = 0.4286f; g[ReverbMix] = 0; g[Cutoff] = 1.0f; g[Detune] = 0;
    e.setPatch(g, true);
    std::vector<float> L, R;
    renderStereo(e, 4800, L, R);
    CHECK(rms(L) < 1e-6f, "silence without notes (rms %g)", rms(L));

    for (int note : { 48, 60, 69, 81 })
    {
        e.reset();
        e.noteOn(note, 0.9f);
        renderStereo(e, 24000, L, R);
        const float p = pitchOf(L, 48000);
        CHECK(std::fabs(p - (float) note) < 0.15f, "note %d detected as %.2f", note, p);
        CHECK(allFinite(L) && allFinite(R), "non-finite output on note %d", note);
    }
    // osc pitch gene: +12 st
    g[Osc1Pitch] = 0.7857f;
    e.setPatch(g, true);
    e.reset();
    e.noteOn(57, 0.9f);
    renderStereo(e, 24000, L, R);
    CHECK(std::fabs(pitchOf(L, 48000) - 69.0f) < 0.15f, "+12 st osc pitch gives %.2f", pitchOf(L, 48000));
}

static void testEnvelopeRelease()
{
    SynthEngine e;
    e.prepare(44100, 256);
    Genome g = defaultGenome();
    g[AmpRelease] = 0.2f; // short
    g[ReverbMix] = 0.0f;
    e.setPatch(g, true);
    e.noteOn(60, 1.0f);
    std::vector<float> L, R;
    renderStereo(e, 22050, L, R);
    CHECK(rms(L, 11025, 22050) > 0.01f, "held note is audible (%g)", rms(L, 11025, 22050));
    e.noteOff(60);
    renderStereo(e, 44100, L, R);
    CHECK(e.activeVoices() == 0, "voice ends after release (%d active)", e.activeVoices());
    CHECK(rms(L, 30000, 44100) < 1e-3f, "tail decays (%g)", rms(L, 30000, 44100));

    // sustain pedal holds the note
    e.reset();
    e.noteOn(60, 1.0f);
    e.setSustain(true);
    e.noteOff(60);
    renderStereo(e, 22050, L, R);
    CHECK(e.activeVoices() == 1, "sustain pedal holds the voice");
    e.setSustain(false);
    renderStereo(e, 44100, L, R);
    CHECK(e.activeVoices() == 0, "pedal up releases");
}

static void testPolyphonyAndStealing()
{
    SynthEngine e;
    e.prepare(48000, 512);
    for (int n = 0; n < 12; ++n) e.noteOn(48 + n, 0.7f);
    CHECK(e.activeVoices() == SynthEngine::kMaxVoices, "voice cap (%d)", e.activeVoices());
    std::vector<float> L, R;
    renderStereo(e, 9600, L, R);
    CHECK(allFinite(L) && allFinite(R), "full chord stays finite and below 0 dBFS");
}

static void testRandomPatchesAreSafe()
{
    // The garden can grow any patch, so every corner of gene space must be stable.
    SynthEngine e;
    e.prepare(48000, 512);
    Rng rng(42);
    std::vector<float> L, R;
    int audible = 0;
    for (int t = 0; t < 60; ++t)
    {
        Genome g;
        for (auto& v : g) v = (t % 10 == 0) ? (rng.uniform() < 0.5f ? 0.0f : 1.0f) : rng.uniform();
        e.reset();
        e.setPatch(g, t % 2 == 0);
        e.noteOn(36 + rng.below(48), rng.uniform(0.2f, 1.0f));
        e.noteOn(36 + rng.below(48), rng.uniform(0.2f, 1.0f));
        renderStereo(e, 12000, L, R);
        e.allNotesOff(false);
        std::vector<float> L2, R2;
        renderStereo(e, 12000, L2, R2);
        CHECK(allFinite(L) && allFinite(R) && allFinite(L2) && allFinite(R2), "random patch %d produced bad samples", t);
        if (rms(L) > 1e-3f) ++audible;
    }
    CHECK(audible > 40, "most random patches make sound (%d/60)", audible);
}

static void testGarden()
{
    Garden gd;
    gd.reseedRandom(7);
    gd.setSeed(defaultGenome());
    // children differ from the seed and from each other
    for (int i = 0; i < Garden::kBranches; ++i)
    {
        const Genome c = gd.child(i);
        float d = 0;
        for (int k = 0; k < NumGenes; ++k) d += std::fabs(c[k] - gd.getSeed()[k]);
        CHECK(d > 0.05f, "branch %d is a real mutation (%g)", i, d);
        for (auto v : c) CHECK(v >= 0 && v <= 1, "child gene in range");
    }
    // length 0 gives the seed back, growing further moves further away
    const Genome atZero = gd.childAt(0, 0.0f);
    for (int k = 0; k < NumGenes; ++k) CHECK(atZero[k] == gd.getSeed()[k], "length 0 = seed");
    float dNear = 0, dFar = 0;
    for (int k = 0; k < NumGenes; ++k)
    {
        dNear += std::fabs(gd.childAt(1, 0.2f)[k] - gd.getSeed()[k]);
        dFar += std::fabs(gd.childAt(1, 0.9f)[k] - gd.getSeed()[k]);
    }
    CHECK(dFar > dNear, "longer branch moves further (%g vs %g)", dFar, dNear);

    // mutation strength
    gd.setMutation(0.05f); gd.regrow();
    float small = 0;
    for (int i = 0; i < 8; ++i) for (int k = 0; k < NumGenes; ++k) small += std::fabs(gd.branch(i).dir[k]);
    gd.setMutation(1.0f); gd.regrow();
    float big = 0;
    for (int i = 0; i < 8; ++i) for (int k = 0; k < NumGenes; ++k) big += std::fabs(gd.branch(i).dir[k]);
    CHECK(big > small * 3.0f, "mutation knob scales branches (%g vs %g)", big, small);

    // locks
    gd.setLocked(Group::Filter, true);
    gd.setLocked(Group::Space, true);
    gd.regrow();
    for (int i = 0; i < 8; ++i)
    {
        const Genome c = gd.child(i);
        for (int k = 0; k < NumGenes; ++k)
            if (geneInfo(k).group == Group::Filter || geneInfo(k).group == Group::Space)
                CHECK(c[k] == gd.getSeed()[k], "locked gene %s moved", geneInfo(k).name);
    }
    const Genome before = gd.getSeed();
    gd.randomSeed();
    for (int k = 0; k < NumGenes; ++k)
        if (gd.isGeneLocked(k)) CHECK(gd.getSeed()[k] == before[k], "random seed kept locked gene %s", geneInfo(k).name);
    gd.setLockMask(0);

    // plant, undo, redo
    const int gen0 = gd.getGeneration();
    const Genome s0 = gd.getSeed();
    const Genome c3 = gd.child(3);
    gd.plant(c3);
    CHECK(gd.getGeneration() == gen0 + 1, "plant advances the generation");
    CHECK(gd.getSeed() == c3, "planted branch becomes the seed");
    gd.undo();
    CHECK(gd.getSeed() == s0 && gd.getGeneration() == gen0, "undo restores the seed");
    gd.redo();
    CHECK(gd.getSeed() == c3, "redo");

    // crossbreed takes every gene from one parent (or close to it)
    Genome a = defaultGenome(), b = defaultGenome();
    for (int k = 0; k < NumGenes; ++k) { a[k] = 0.1f; b[k] = 0.9f; }
    gd.crossbreed(a, b);
    int fromA = 0, fromB = 0;
    for (int k = 0; k < NumGenes; ++k)
    {
        const float v = gd.getSeed()[k];
        CHECK(v <= 0.31f || v >= 0.69f, "crossbred gene %d near a parent (%g)", k, v);
        if (v < 0.5f) ++fromA; else ++fromB;
    }
    CHECK(fromA > 0 && fromB > 0, "crossbreed uses both parents (%d/%d)", fromA, fromB);

    // branch targets (matching)
    Genome tgt = gd.getSeed();
    tgt[Cutoff] = 0.1f;
    gd.setBranchTarget(2, tgt, 0.6f);
    CHECK(std::fabs(gd.child(2)[Cutoff] - 0.1f) < 1e-4f, "branch target reached at its length");

    // serialize round trip
    gd.setMutation(0.66f);
    gd.setLocked(Group::Pitch, true);
    const std::string s = gd.serialize();
    Garden g2;
    CHECK(g2.deserialize(s), "deserialize");
    CHECK(g2.getGeneration() == gd.getGeneration(), "generation restored");
    CHECK(g2.isLocked(Group::Pitch) && !g2.isLocked(Group::Tone), "locks restored");
    CHECK(std::fabs(g2.getMutation() - 0.66f) < 1e-4f, "mutation restored");
    for (int i = 0; i < 8; ++i)
        for (int k = 0; k < NumGenes; ++k) CHECK(std::fabs(g2.child(i)[k] - gd.child(i)[k]) < 1e-4f, "branch %d gene %d restored", i, k);
    CHECK(!g2.deserialize("garbage"), "rejects bad data");
}

static void testFeatures()
{
    FeatureExtractor fx;
    std::vector<float> a((size_t) kMatchRate), b((size_t) kMatchRate), c((size_t) kMatchRate);
    for (size_t i = 0; i < a.size(); ++i)
    {
        const float t = (float) i / (float) kMatchRate;
        a[i] = std::sin(6.2831853f * 220.0f * t) * std::exp(-t * 3.0f);
        b[i] = 0.3f * a[i]; // same sound, quieter
        c[i] = (std::fmod(t * 1500.0f, 1.0f) * 2.0f - 1.0f) * (t < 0.5f ? 1.0f : 0.0f); // bright, gated saw
    }
    const auto fa = fx.compute(a.data(), (int) a.size());
    const auto fb = fx.compute(b.data(), (int) b.size());
    const auto fc = fx.compute(c.data(), (int) c.size());
    CHECK(featureDistance(fa, fa) < 1e-6f, "self distance is zero");
    CHECK(featureDistance(fa, fb) < 0.01f, "level does not matter (%g)", featureDistance(fa, fb));
    CHECK(featureDistance(fa, fc) > 0.15f, "different sounds are far apart (%g)", featureDistance(fa, fc));

    // resampling keeps pitch
    std::vector<float> s48(48000);
    for (size_t i = 0; i < s48.size(); ++i) s48[i] = std::sin(6.2831853f * 330.0f * (float) i / 48000.0f);
    const auto r = resampleTo(s48.data(), (int) s48.size(), 48000.0, kMatchRate);
    const float p = detectPitchMidi(r.data(), (int) r.size(), kMatchRate);
    CHECK(std::fabs(p - (69.0f + 12.0f * std::log2(330.0f / 440.0f))) < 0.1f, "resampled pitch (%.2f)", p);

    // noise has no pitch
    Rng rng(3);
    std::vector<float> nz(22050);
    for (auto& v : nz) v = rng.uniform(-1, 1);
    CHECK(detectPitchMidi(nz.data(), (int) nz.size(), kMatchRate) < 0, "noise is unpitched");
}

static void testMatching()
{
    // Target: a known patch played at a known note. The search should find something much
    // closer than random patches, and find the right pitch.
    const auto& presets = factoryPresets();
    Genome secret = presets[11].genome; // a pluck
    secret[Cutoff] = 0.5f;
    secret[AmpDecay] = 0.5f;
    SynthEngine e;
    e.prepare(44100, 512);
    std::vector<float> target;
    renderNote(e, secret, true, 64.0f, 44100, 30000, target);

    Matcher m;
    CHECK(m.setTarget(target.data(), (int) target.size(), 44100.0, 1.0f), "target accepted");
    CHECK(m.isTargetPitched() && std::fabs(m.getTargetNote() - 64.0f) < 0.3f, "target note %.2f", m.getTargetNote());

    // random baseline
    MatchConfig cfg;
    cfg.population = 16;
    cfg.generations = 14;
    cfg.randomSeed = 99;
    m.start(defaultGenome(), {}, cfg);
    Rng rng(5);
    std::vector<float> randomDist;
    for (int i = 0; i < 16; ++i)
    {
        Genome g;
        for (auto& v : g) v = rng.uniform();
        randomDist.push_back(m.evaluate(g));
    }
    std::sort(randomDist.begin(), randomDist.end());
    const float median = randomDist[randomDist.size() / 2];

    const float startBest = m.bestDistance();
    auto t0 = std::chrono::steady_clock::now();
    while (m.step()) {}
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    const float best = m.bestDistance();
    std::printf("match: random median %.3f, start best %.3f, final %.3f (%.0f%%), %d evals in %.1f s\n",
                median, startBest, best, similarityPercent(best), m.getEvaluations(), secs);
    CHECK(best <= startBest, "search never gets worse");
    CHECK(best < median * 0.5f, "match beats random patches clearly (%.3f vs %.3f)", best, median);
    CHECK(best < 0.12f, "match is close (%.3f)", best);
    const auto top = m.topDiverse(8);
    CHECK(top.size() == 8, "8 results for the branches (%d)", (int) top.size());

    // with presets as starting points and the true patch among them, it should be found
    m.start(defaultGenome(), { secret }, cfg);
    CHECK(m.bestDistance() < 0.01f, "exact patch scores ~0 (%.4f)", m.bestDistance());

    // locks are respected
    cfg.lockMask = 1u << (int) Group::Space;
    Genome anchor = defaultGenome();
    anchor[ReverbMix] = 0.9f;
    m.start(anchor, {}, cfg);
    while (m.step()) {}
    CHECK(m.best()[ReverbMix] == 0.9f, "locked Space genes keep the current values");

    // silence is rejected
    std::vector<float> silent(44100, 0.0f);
    CHECK(!m.setTarget(silent.data(), (int) silent.size(), 44100.0), "silent target rejected");
}

static void testPresets()
{
    const auto& presets = factoryPresets();
    CHECK(presets.size() >= 20, "at least 20 presets (%d)", (int) presets.size());
    SynthEngine e;
    e.prepare(48000, 512);
    std::vector<float> L, R;
    for (const auto& p : presets)
    {
        e.reset();
        e.setPatch(p.genome, p.tonal);
        e.noteOn(p.category == "Bass" ? 36 : 60, 0.8f);
        renderStereo(e, 24000, L, R);
        CHECK(allFinite(L) && allFinite(R), "preset %s output", p.name.c_str());
        float peak = 0;
        for (float v : L) peak = std::max(peak, std::fabs(v));
        CHECK(rms(L) > 0.005f || peak > 0.1f, "preset %s is audible (rms %g, peak %g)", p.name.c_str(), rms(L), peak);
        CHECK(rms(L) < 0.6f, "preset %s is not too loud (%g)", p.name.c_str(), rms(L));
        for (auto v : p.genome) CHECK(v >= 0 && v <= 1, "preset %s gene range", p.name.c_str());
    }
}

static void testCpu()
{
    SynthEngine e;
    e.prepare(48000, 512);
    Genome g = factoryPresets()[3].genome; // big pad with all effects
    g[DelayMix] = 0.5f; g[Chorus] = 0.6f; g[ReverbMix] = 0.6f; g[FmAmount] = 0.4f;
    e.setPatch(g, true);
    for (int n = 0; n < 8; ++n) e.noteOn(48 + n * 3, 0.8f);
    std::vector<float> L(512), R(512);
    const int blocks = (int) (48000.0 * 5 / 512);
    auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < blocks; ++b) e.render(L.data(), R.data(), 512);
    const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
    std::printf("cpu: 8 voices + fx, 5 s of audio in %.3f s (%.1f%% of real time)\n", secs, secs / 5.0 * 100.0);
    CHECK(secs < 2.5, "8 voices with effects run well under real time (%.2f s for 5 s)", secs);
}

int main()
{
    testGeneTable();
    testPitchAndSilence();
    testEnvelopeRelease();
    testPolyphonyAndStealing();
    testRandomPatchesAreSafe();
    testGarden();
    testFeatures();
    testPresets();
    testMatching();
    testCpu();
    if (failures == 0) std::printf("All Seed Synth engine tests passed.\n");
    else std::printf("%d check(s) failed.\n", failures);
    return failures == 0 ? 0 : 1;
}
