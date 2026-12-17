#include "Presets.h"
#include "Params.h"
#include "PluginProcessor.h"
#include <array>

namespace {
using V = std::vector<std::pair<juce::String, float>>;

// Routing / output params that presets never touch.
bool isRouting(const juce::String& id) {
    if (id == ids::midiOut || id == ids::triggerMode || id == ids::followMidi || id == ids::baseNote
        || id == ids::exportBars || id == ids::synthOn || id == ids::synthVol)
        return true;
    return id.startsWith("l") && id.endsWith(juce::String("_") + ids::key::chan);
}

// Compact factory-preset description. Chained setters keep each preset to a few lines.
struct Spec {
    const char* name; const char* cat;
    int scale = 7, root = 0, transpose = 0;
    float humT = 0.f, humV = 0.f, chance = 1.f;
    unsigned seed = 1;
    int wave = 3;
    float atk = 0.45f, rel = 0.55f, cut = 0.55f, space = 0.4f;
    std::array<dg::LoopSettings, dg::kNumLoops> loops;

    Spec(const char* n, const char* c) : name(n), cat(c) { for (int i = 0; i < dg::kNumLoops; ++i) loops[(size_t) i] = dg::defaultLoop(i); }
    Spec& S(int sc, int r) { scale = sc; root = r; return *this; }
    Spec& H(float t, float v) { humT = t; humV = v; return *this; }
    Spec& Sd(unsigned s) { seed = s; return *this; }
    Spec& Syn(int w, float a, float r, float c, float sp) { wave = w; atk = a; rel = r; cut = c; space = sp; return *this; }
    // loop i: length, rate, octave, density, note length (steps), low/high degree
    Spec& L(int i, int len, int rate, int oct, float dens, float noteLen, int lo, int hi) {
        auto& l = loops[(size_t) i]; l.on = true; l.length = len; l.rate = rate; l.octave = oct; l.density = dens; l.noteLen = noteLen; l.low = lo; l.high = hi; return *this;
    }
    Spec& Off(int i) { loops[(size_t) i].on = false; return *this; }
    Spec& F(int i, int shape, float depth) { loops[(size_t) i].shape = shape; loops[(size_t) i].depth = depth; return *this; }
    Spec& E(int i, int p, int r, float mix) { auto& l = loops[(size_t) i]; l.euclidPulses = p; l.euclidRot = r; l.euclidMix = mix; return *this; }
    Spec& D(int i, float drift, float chord) { loops[(size_t) i].drift = drift; loops[(size_t) i].chordBias = chord; return *this; }
    Spec& V(int i, int vel, float var) { loops[(size_t) i].velocity = vel; loops[(size_t) i].velVar = var; return *this; }
    Spec& Ph(int i, int ph) { loops[(size_t) i].phase = ph; return *this; }
};

V toValues(const Spec& s) {
    V v;
    v.push_back({ ids::scale, (float) s.scale });
    v.push_back({ ids::root, (float) s.root });
    v.push_back({ ids::transpose, (float) s.transpose });
    v.push_back({ ids::chance, s.chance });
    v.push_back({ ids::seed, (float) s.seed });
    v.push_back({ ids::humTime, s.humT });
    v.push_back({ ids::humVel, s.humV });
    v.push_back({ ids::synthWave, (float) s.wave });
    v.push_back({ ids::synthAttack, s.atk });
    v.push_back({ ids::synthRelease, s.rel });
    v.push_back({ ids::synthCutoff, s.cut });
    v.push_back({ ids::synthSpace, s.space });
    for (int i = 0; i < dg::kNumLoops; ++i) {
        const auto& l = s.loops[(size_t) i];
        auto add = [&](const char* k, float x) { v.push_back({ ids::loopId(i, k), x }); };
        add(ids::key::on, l.on ? 1.f : 0.f); add(ids::key::len, (float) l.length); add(ids::key::rate, (float) l.rate);
        add(ids::key::oct, (float) l.octave); add(ids::key::dens, l.density); add(ids::key::shape, (float) l.shape);
        add(ids::key::depth, l.depth); add(ids::key::eucP, (float) l.euclidPulses); add(ids::key::eucR, (float) l.euclidRot);
        add(ids::key::eucMix, l.euclidMix); add(ids::key::noteLen, l.noteLen); add(ids::key::vel, (float) l.velocity);
        add(ids::key::velVar, l.velVar); add(ids::key::drift, l.drift); add(ids::key::low, (float) l.low);
        add(ids::key::high, (float) l.high); add(ids::key::chord, l.chordBias); add(ids::key::phase, (float) l.phase);
    }
    return v;
}

// scale indices: 0 Major 1 Minor 2 Dorian 3 Phrygian 4 Lydian 5 Mixolydian 6 Harm.Minor 7 Maj.Penta 8 Min.Penta
// 9 Susp.Penta 10 Whole Tone 11 Hirajoshi 12 Insen 13 Lydian Dom.   rates: 0 1/16 1 1/8 2 1/4 3 1/2 4 1 bar 5 2 bars
// waves: 0 Sine 1 Triangle 2 Soft saw 3 Pad.  shapes: 1 ramp up 2 ramp down 3 arch 4 valley 5 accents 6 scatter 7 waves
std::vector<Spec> buildSpecs() {
    std::vector<Spec> p;
    auto add = [&](Spec s) { p.push_back(std::move(s)); };
    // ---- Airports: long, soft notes on incommensurate loops
    add(Spec("Terminal Drift", "Airports").S(7, 0).Sd(11).Syn(3, 0.6f, 0.7f, 0.5f, 0.55f)
        .L(0, 17, 3, 0, 0.30f, 5.f, -2, 6).L(1, 19, 3, 0, 0.28f, 6.f, -2, 6).L(2, 23, 3, -1, 0.25f, 7.f, -3, 4).L(3, 29, 3, 1, 0.20f, 5.f, 0, 7).D(0, 0.15f, 0.7f));
    add(Spec("Long Wait", "Airports").S(4, 5).Sd(23).Syn(3, 0.7f, 0.75f, 0.45f, 0.6f)
        .L(0, 13, 4, 0, 0.45f, 2.f, -3, 5).L(1, 11, 4, -1, 0.40f, 2.f, -3, 3).L(2, 7, 3, 0, 0.30f, 3.f, 0, 6).Off(3));
    add(Spec("Gate Lights", "Airports").S(0, 7).Sd(5).Syn(1, 0.5f, 0.6f, 0.6f, 0.5f)
        .L(0, 21, 3, 0, 0.30f, 4.f, -2, 7).L(1, 25, 3, 1, 0.22f, 3.f, 0, 7).L(2, 31, 3, -1, 0.22f, 8.f, -4, 2).L(3, 37, 3, 0, 0.18f, 4.f, -1, 6).V(1, 60, 0.4f));
    add(Spec("Lost Luggage", "Airports").S(7, 9).Sd(77).Syn(3, 0.65f, 0.8f, 0.4f, 0.65f).H(0.2f, 0.2f)
        .L(0, 9, 3, 0, 0.35f, 6.f, -3, 4).L(1, 14, 4, -1, 0.5f, 2.f, -2, 3).L(2, 27, 3, 0, 0.2f, 5.f, 0, 7).Off(3));
    // ---- Pulse: audible polymeter
    add(Spec("Slow Pulse 5:7", "Pulse").S(7, 2).Sd(3).Syn(1, 0.2f, 0.45f, 0.6f, 0.35f)
        .L(0, 5, 2, 0, 0.8f, 1.5f, -2, 5).L(1, 7, 2, 0, 0.8f, 1.5f, -2, 5).Off(2).Off(3).D(0, 0.05f, 0.8f).D(1, 0.05f, 0.8f));
    add(Spec("Phase Garden", "Pulse").S(5, 7).Sd(31).Syn(1, 0.15f, 0.5f, 0.65f, 0.4f)
        .L(0, 8, 1, 0, 0.6f, 2.f, -2, 7).L(1, 9, 1, 0, 0.55f, 2.f, -2, 7).L(2, 11, 1, -1, 0.4f, 3.f, -3, 3).L(3, 12, 1, 1, 0.35f, 1.f, 0, 7).F(0, 3, 0.6f).F(1, 4, 0.6f));
    add(Spec("Euclid Rain", "Pulse").S(8, 9).Sd(19).Syn(0, 0.1f, 0.4f, 0.7f, 0.5f)
        .L(0, 16, 0, 1, 0.9f, 2.f, 0, 7).L(1, 12, 0, 0, 0.9f, 3.f, -2, 5).Off(2).Off(3).E(0, 5, 0, 1.f).E(1, 7, 2, 1.f).V(0, 70, 0.5f));
    add(Spec("Polymeter Bloom", "Pulse").S(4, 2).Sd(42).Syn(3, 0.3f, 0.6f, 0.55f, 0.5f)
        .L(0, 3, 2, 0, 0.7f, 2.f, -1, 5).L(1, 4, 2, 0, 0.7f, 2.f, -1, 5).L(2, 5, 2, -1, 0.6f, 3.f, -2, 3).L(3, 7, 2, 1, 0.5f, 2.f, 0, 7).F(3, 1, 0.5f));
    add(Spec("Clockwork Dew", "Pulse").S(2, 4).Sd(8).Syn(1, 0.05f, 0.35f, 0.7f, 0.35f)
        .L(0, 16, 0, 1, 0.5f, 1.f, 0, 9).L(1, 13, 0, 0, 0.5f, 1.f, -2, 7).L(2, 11, 1, -1, 0.5f, 2.f, -3, 3).Off(3).F(0, 5, 0.8f).D(0, 0.3f, 0.5f));
    // ---- Bells
    add(Spec("Glass Bells", "Bells").S(4, 0).Sd(14).Syn(0, 0.0f, 0.8f, 0.8f, 0.6f)
        .L(0, 11, 2, 1, 0.4f, 6.f, 0, 9).L(1, 13, 2, 2, 0.3f, 8.f, 0, 7).L(2, 17, 3, 0, 0.3f, 6.f, -2, 5).Off(3).V(0, 70, 0.4f).V(1, 55, 0.4f));
    add(Spec("Music Box Fog", "Bells").S(0, 7).Sd(61).Syn(1, 0.0f, 0.55f, 0.7f, 0.55f)
        .L(0, 12, 1, 1, 0.45f, 3.f, 0, 7).L(1, 15, 1, 1, 0.35f, 3.f, 0, 7).L(2, 9, 2, 0, 0.3f, 4.f, -2, 4).Off(3).D(0, 0.1f, 0.8f));
    add(Spec("Wind Chimes", "Bells").S(7, 4).Sd(99).Syn(0, 0.0f, 0.9f, 0.9f, 0.55f).H(0.6f, 0.4f)
        .L(0, 32, 0, 2, 0.12f, 12.f, 0, 9).L(1, 24, 0, 1, 0.12f, 14.f, 0, 9).L(2, 40, 0, 1, 0.1f, 12.f, 0, 9).L(3, 17, 1, 2, 0.1f, 8.f, 0, 9).D(0, 0.8f, 0.3f).D(1, 0.8f, 0.3f));
    add(Spec("Kalimba Drops", "Bells").S(8, 2).Sd(27).Syn(1, 0.0f, 0.4f, 0.55f, 0.35f).H(0.3f, 0.3f)
        .L(0, 7, 1, 0, 0.5f, 2.f, 0, 7).L(1, 10, 1, 1, 0.4f, 2.f, 0, 7).L(2, 6, 2, -1, 0.35f, 3.f, -2, 3).Off(3).D(0, 0.3f, 0.6f));
    add(Spec("Singing Bowls", "Bells").S(9, 0).Sd(88).Syn(0, 0.35f, 0.9f, 0.55f, 0.7f)
        .L(0, 19, 4, 0, 0.6f, 1.f, -2, 4).L(1, 23, 4, -1, 0.5f, 1.f, -2, 4).L(2, 29, 5, 1, 0.5f, 1.f, 0, 4).Off(3).V(0, 60, 0.2f));
    // ---- Pads
    add(Spec("Warm Cloud", "Pads").S(7, 5).Sd(2).Syn(3, 0.8f, 0.85f, 0.35f, 0.6f)
        .L(0, 8, 4, 0, 0.7f, 1.2f, -2, 4).L(1, 12, 4, -1, 0.6f, 1.2f, -2, 4).L(2, 5, 5, -1, 0.5f, 1.f, -3, 2).Off(3).V(0, 65, 0.2f));
    add(Spec("Deep Pad Wash", "Pads").S(1, 9).Sd(53).Syn(3, 0.85f, 0.9f, 0.3f, 0.7f)
        .L(0, 9, 4, -1, 0.6f, 1.5f, -3, 4).L(1, 7, 4, 0, 0.5f, 1.5f, -2, 5).L(2, 4, 5, -2, 0.7f, 1.f, 0, 2).Off(3));
    add(Spec("Dorian Tides", "Pads").S(2, 2).Sd(35).Syn(3, 0.6f, 0.7f, 0.45f, 0.5f)
        .L(0, 14, 3, 0, 0.45f, 4.f, -3, 6).L(1, 18, 3, 0, 0.4f, 4.f, -3, 6).L(2, 10, 4, -1, 0.5f, 1.5f, -2, 3).L(3, 22, 3, 1, 0.25f, 4.f, 0, 7).F(0, 7, 0.7f).F(1, 7, 0.7f));
    add(Spec("Suspended Hours", "Pads").S(9, 7).Sd(66).Syn(3, 0.75f, 0.8f, 0.4f, 0.6f)
        .L(0, 11, 4, 0, 0.6f, 1.5f, -2, 5).L(1, 13, 4, 0, 0.55f, 1.5f, -2, 5).L(2, 17, 4, -1, 0.45f, 1.5f, -2, 3).Off(3));
    add(Spec("Slow Aurora", "Pads").S(4, 10).Sd(72).Syn(2, 0.8f, 0.9f, 0.3f, 0.7f).H(0.1f, 0.1f)
        .L(0, 23, 3, 0, 0.4f, 6.f, -2, 6).L(1, 29, 3, 1, 0.3f, 6.f, 0, 7).L(2, 19, 4, -1, 0.5f, 2.f, -3, 3).L(3, 31, 3, 0, 0.25f, 8.f, 0, 6).V(3, 55, 0.3f));
    // ---- Dark
    add(Spec("Phrygian Cellar", "Dark").S(3, 4).Sd(13).Syn(2, 0.65f, 0.8f, 0.25f, 0.65f)
        .L(0, 13, 3, -1, 0.35f, 5.f, -3, 3).L(1, 17, 3, -1, 0.3f, 6.f, -3, 3).L(2, 7, 4, -2, 0.5f, 1.5f, 0, 2).Off(3).V(0, 70, 0.2f));
    add(Spec("Hollow Hall", "Dark").S(6, 9).Sd(48).Syn(3, 0.7f, 0.85f, 0.3f, 0.8f)
        .L(0, 19, 3, 0, 0.3f, 6.f, -2, 6).L(1, 25, 3, -1, 0.25f, 7.f, -3, 4).L(2, 11, 4, -1, 0.4f, 2.f, -2, 3).Off(3).V(0, 60, 0.4f));
    add(Spec("Night Shift", "Dark").S(1, 0).Sd(91).Syn(1, 0.3f, 0.7f, 0.3f, 0.55f)
        .L(0, 12, 2, -1, 0.5f, 3.f, -2, 4).L(1, 9, 2, 0, 0.35f, 2.f, -1, 5).L(2, 5, 3, -2, 0.6f, 4.f, 0, 2).Off(3).F(0, 2, 0.6f));
    add(Spec("Low Embers", "Dark").S(8, 7).Sd(104).Syn(2, 0.55f, 0.75f, 0.22f, 0.5f)
        .L(0, 15, 3, -2, 0.4f, 4.f, -2, 4).L(1, 10, 3, -1, 0.3f, 5.f, -2, 4).L(2, 21, 4, -1, 0.3f, 2.f, 0, 4).Off(3).H(0.3f, 0.2f));
    add(Spec("Insen Shadows", "Dark").S(12, 2).Sd(57).Syn(3, 0.6f, 0.8f, 0.35f, 0.7f)
        .L(0, 14, 3, 0, 0.35f, 5.f, -2, 5).L(1, 18, 3, 1, 0.25f, 5.f, 0, 6).L(2, 9, 4, -1, 0.4f, 2.f, -2, 3).Off(3));
    // ---- Sparse
    add(Spec("Few Notes", "Sparse").S(7, 0).Sd(9).Syn(1, 0.2f, 0.7f, 0.5f, 0.55f)
        .L(0, 29, 3, 0, 0.1f, 6.f, -2, 5).L(1, 37, 3, 0, 0.08f, 6.f, -2, 5).Off(2).Off(3));
    add(Spec("Raindrop Minimal", "Sparse").S(0, 0).Sd(121).Syn(0, 0.0f, 0.55f, 0.75f, 0.5f).H(0.7f, 0.4f)
        .L(0, 24, 0, 1, 0.12f, 4.f, 0, 7).L(1, 19, 0, 1, 0.12f, 4.f, 0, 7).Off(2).Off(3).D(0, 0.9f, 0.4f).D(1, 0.9f, 0.4f));
    add(Spec("Single Thread", "Sparse").S(2, 9).Sd(34).Syn(3, 0.55f, 0.75f, 0.45f, 0.5f)
        .L(0, 13, 3, 0, 0.5f, 5.f, -3, 5).Off(1).Off(2).Off(3).D(0, 0.2f, 0.6f));
    add(Spec("Quiet Room", "Sparse").S(7, 3).Sd(205).Syn(1, 0.35f, 0.6f, 0.4f, 0.4f)
        .L(0, 16, 4, 0, 0.3f, 1.f, -2, 4).L(1, 12, 4, -1, 0.25f, 1.f, -2, 3).Off(2).Off(3).V(0, 55, 0.3f).V(1, 50, 0.3f));
    add(Spec("Dust", "Sparse").S(10, 0).Sd(300).Syn(0, 0.0f, 0.5f, 0.8f, 0.6f).H(0.8f, 0.5f)
        .L(0, 33, 0, 2, 0.08f, 6.f, 0, 7).L(1, 41, 0, 1, 0.07f, 6.f, 0, 7).L(2, 47, 0, 0, 0.07f, 6.f, -2, 5).Off(3).D(0, 1.f, 0.f));
    // ---- Euclid
    add(Spec("Tresillo Haze", "Euclid").S(7, 0).Sd(17).Syn(3, 0.3f, 0.5f, 0.5f, 0.45f)
        .L(0, 8, 1, 0, 0.9f, 2.f, -2, 5).L(1, 16, 1, -1, 0.9f, 3.f, -3, 3).Off(2).Off(3).E(0, 3, 0, 1.f).E(1, 5, 1, 1.f).D(0, 0.05f, 0.8f));
    add(Spec("Cinquillo Mist", "Euclid").S(4, 7).Sd(26).Syn(1, 0.2f, 0.5f, 0.6f, 0.5f)
        .L(0, 8, 1, 0, 0.9f, 2.f, 0, 7).L(1, 12, 1, 1, 0.9f, 2.f, 0, 7).L(2, 16, 1, -1, 0.9f, 4.f, -3, 3).Off(3).E(0, 5, 0, 1.f).E(1, 7, 3, 0.9f).E(2, 3, 0, 1.f));
    add(Spec("Prime Pulse", "Euclid").S(8, 4).Sd(83).Syn(1, 0.05f, 0.4f, 0.65f, 0.4f)
        .L(0, 16, 0, 0, 0.9f, 2.f, -2, 6).L(1, 12, 0, 1, 0.9f, 2.f, 0, 7).L(2, 20, 1, -1, 0.9f, 3.f, -3, 3).L(3, 18, 0, 0, 0.9f, 2.f, 0, 5)
        .E(0, 7, 0, 1.f).E(1, 5, 2, 1.f).E(2, 3, 0, 1.f).E(3, 11, 4, 0.9f).V(3, 60, 0.4f));
    add(Spec("Ring Counter", "Euclid").S(11, 9).Sd(110).Syn(0, 0.0f, 0.5f, 0.7f, 0.5f)
        .L(0, 9, 1, 1, 0.9f, 2.f, 0, 7).L(1, 10, 1, 0, 0.9f, 2.f, -2, 5).L(2, 11, 1, -1, 0.9f, 3.f, -2, 3).L(3, 12, 1, 0, 0.9f, 2.f, 0, 5)
        .E(0, 4, 0, 1.f).E(1, 4, 1, 1.f).E(2, 4, 2, 1.f).E(3, 4, 3, 1.f));
    return p;
}
}

const std::vector<PresetManager::Entry>& PresetManager::factory() {
    static const std::vector<Entry> f = [] {
        std::vector<Entry> v;
        v.push_back({ "Init", "Init", toValues(Spec("Init", "Init")) });
        for (auto& s : buildSpecs()) v.push_back({ s.name, s.cat, toValues(s) });
        return v;
    }();
    return f;
}

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& s, DriftProcessor& o, juce::UndoManager* u)
    : apvts(s), owner(o), undo(u) { rescanUser(); }

juce::File PresetManager::getUserFolder() const {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("DriftGenerator").getChildFile("Presets");
}

int PresetManager::getNumFactory() const { return (int) factory().size(); }
juce::StringArray PresetManager::getNames() const { return names; }

juce::String PresetManager::getCategory(int i) const {
    return isFactory(i) ? factory()[(size_t) i].category : (i >= 0 && i < names.size() ? juce::String("User") : juce::String());
}

juce::StringArray PresetManager::getCategories() const {
    juce::StringArray c;
    for (auto& e : factory()) c.addIfNotAlreadyThere(e.category);
    c.addIfNotAlreadyThere("User");
    return c;
}

void PresetManager::rescanUser() {
    names.clear(); userNames.clear();
    for (auto& e : factory()) names.add(e.name);
    auto files = getUserFolder().findChildFiles(juce::File::findFiles, false, "*.dgp");
    files.sort();
    for (auto& f : files) {
        const auto n = f.getFileNameWithoutExtension();
        userNames.add(n);
        names.add(n);
    }
    currentIndex = names.indexOf(currentName);
}

void PresetManager::resetAllToDefaults() {
    for (auto* p : apvts.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p))
            if (!isRouting(r->paramID)) r->setValueNotifyingHost(r->getDefaultValue());
}

void PresetManager::applyValues(const std::vector<std::pair<juce::String, float>>& values) {
    for (auto& kv : values)
        if (auto* p = apvts.getParameter(kv.first))
            p->setValueNotifyingHost(p->convertTo0to1(kv.second));
}

void PresetManager::loadIndex(int index) {
    if (index < 0 || index >= names.size()) return;
    if (undo) undo->beginNewTransaction("Load preset");
    if (isFactory(index)) {
        resetAllToDefaults();
        applyValues(factory()[(size_t) index].values);
    } else {
        loadUserFile(getUserFolder().getChildFile(names[index] + ".dgp"));
    }
    currentName = names[index];
    currentIndex = index;
}

bool PresetManager::loadByName(const juce::String& name) {
    const int i = names.indexOf(name);
    if (i < 0) return false;
    loadIndex(i);
    return true;
}

void PresetManager::loadUserFile(const juce::File& f) {
    auto xml = juce::XmlDocument::parse(f);
    if (xml == nullptr) return;
    resetAllToDefaults();
    V values;
    for (auto* c : xml->getChildWithTagNameIterator("P")) {
        const auto id = c->getStringAttribute("id");
        if (id.isEmpty() || isRouting(id) || !c->hasAttribute("value")) continue;
        values.push_back({ id, (float) c->getDoubleAttribute("value") });
    }
    applyValues(values);
}

bool PresetManager::saveUser(const juce::String& rawName) {
    auto name = juce::File::createLegalFileName(rawName.trim());
    if (name.isEmpty()) return false;
    if (getNames().indexOf(name) >= 0 && isFactory(getNames().indexOf(name))) name += " User";
    auto dir = getUserFolder();
    if (!dir.createDirectory()) return false;
    juce::XmlElement xml("DGPreset");
    xml.setAttribute("presetName", name);
    for (auto* p : apvts.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p)) {
            if (isRouting(r->paramID)) continue;
            auto* e = xml.createNewChildElement("P");
            e->setAttribute("id", r->paramID);
            e->setAttribute("value", (double) r->convertFrom0to1(r->getValue()));
        }
    if (!xml.writeTo(dir.getChildFile(name + ".dgp"))) return false;
    currentName = name;
    rescanUser();
    return true;
}

bool PresetManager::deleteUser(const juce::String& name) {
    if (!userNames.contains(name)) return false;
    const bool ok = getUserFolder().getChildFile(name + ".dgp").deleteFile();
    rescanUser();
    return ok;
}

void PresetManager::next() {
    if (names.isEmpty()) return;
    loadIndex(currentIndex < 0 ? 0 : (currentIndex + 1) % names.size());
}
void PresetManager::prev() {
    if (names.isEmpty()) return;
    loadIndex(currentIndex < 0 ? names.size() - 1 : (currentIndex + names.size() - 1) % names.size());
}

void PresetManager::setCurrentName(const juce::String& n) {
    currentName = n.isEmpty() ? "Init" : n;
    currentIndex = names.indexOf(currentName);
}

void PresetManager::storeSlot(int slot) {
    if (slot < 0 || slot > 1) return;
    slots[slot] = apvts.copyState();
    slotValid[slot] = true;
}

void PresetManager::recallSlot(int slot) {
    if (slot < 0 || slot > 1) return;
    if (slot == currentSlot && slotValid[slot]) return;
    storeSlot(currentSlot);                          // keep edits made in the slot we are leaving
    currentSlot = slot;
    if (!slotValid[slot]) { storeSlot(slot); return; }   // empty: becomes a copy of current
    if (undo) undo->beginNewTransaction("A/B compare");
    apvts.replaceState(slots[slot].createCopy());
}

void PresetManager::writeExtra(juce::XmlElement& parent) const {
    auto* meta = parent.createNewChildElement("DGMeta");
    meta->setAttribute("presetName", currentName);
    meta->setAttribute("currentSlot", currentSlot);
    for (int i = 0; i < 2; ++i)
        if (slotValid[i]) {
            auto* se = meta->createNewChildElement(i == 0 ? "SlotA" : "SlotB");
            if (auto x = slots[i].createXml()) se->addChildElement(x.release());
        }
}

void PresetManager::readExtra(juce::XmlElement& parent) {
    if (auto* meta = parent.getChildByName("DGMeta")) {
        setCurrentName(meta->getStringAttribute("presetName", "Init"));
        currentSlot = juce::jlimit(0, 1, meta->getIntAttribute("currentSlot", 0));
        for (int i = 0; i < 2; ++i) {
            slots[i] = {};
            slotValid[i] = false;
            if (auto* s = meta->getChildByName(i == 0 ? "SlotA" : "SlotB"))
                if (auto* inner = s->getFirstChildElement()) {
                    slots[i] = juce::ValueTree::fromXml(*inner);
                    slotValid[i] = slots[i].isValid();
                }
        }
        parent.removeChildElement(meta, true);
    }
}
