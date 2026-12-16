#include "Presets.h"
#include "Params.h"
#include "PluginProcessor.h"
#include <array>

namespace {
using V = std::vector<std::pair<juce::String, float>>;

// Routing / output params that presets never touch.
bool isRouting(const juce::String& id) {
    return id == ids::outChannel || id == ids::midiOut || id == ids::triggerMode || id == ids::synthOn
        || id == ids::synthVol || id == ids::exportBars || id == ids::baseNote || id == ids::followMidi
        || id == ids::restart;
}

// Compact factory-preset description. Chained setters keep each preset to a few lines.
struct Spec {
    const char* name; const char* cat;
    int scale = 5, root = 0, rate = 2, feel = 0;
    float swing = 0.f, gate = 1.f;
    int oct = 0, trans = 0;
    float humV = 0.f, humT = 0.f;
    int style = 1, len = 16;
    float dens = 0.7f, rep = 0.2f, leap = 0.25f, contour = 0.f;
    int lo = -4, hi = 7;
    float octj = 0.08f, acc = 0.25f, velvar = 0.3f;
    int velbase = 90;
    float lenvar = 0.3f, slide = 0.1f, tie = 0.08f, ratchet = 0.08f, chvar = 0.f;
    bool down = true;
    unsigned seed = 1;
    int wave = 0;
    float cut = 0.5f, res = 0.2f, env = 0.4f, decay = 0.4f, glide = 0.3f;
    int euP = -1, euR = 0;
    bool ccA = false, ccB = false;
    std::vector<std::array<int, 4>> cfgs;   // lane, length, direction, speed

    Spec(const char* n, const char* c) : name(n), cat(c) {}
    Spec& Sc(int s, int r) { scale = s; root = r; return *this; }
    Spec& Rt(int r, int f, float sw, float g) { rate = r; feel = f; swing = sw; gate = g; return *this; }
    Spec& Oc(int o, int t = 0) { oct = o; trans = t; return *this; }
    Spec& Hu(float v, float t) { humV = v; humT = t; return *this; }
    Spec& Ri(int st, int l, float d, float rp, float lp, float ct) { style = st; len = l; dens = d; rep = rp; leap = lp; contour = ct; return *this; }
    Spec& Rg(int l, int h, float oj) { lo = l; hi = h; octj = oj; return *this; }
    Spec& Vl(float a, float vv, int vb) { acc = a; velvar = vv; velbase = vb; return *this; }
    Spec& Ex(float lv, float sl, float ti, float ra, float cv) { lenvar = lv; slide = sl; tie = ti; ratchet = ra; chvar = cv; return *this; }
    Spec& Sd(unsigned s) { seed = s; return *this; }
    Spec& Sy(int w, float c, float r, float e, float d, float g) { wave = w; cut = c; res = r; env = e; decay = d; glide = g; return *this; }
    Spec& Eu(int p, int r = 0) { euP = p; euR = r; return *this; }
    Spec& Cc(bool a, bool b) { ccA = a; ccB = b; return *this; }
    Spec& Cf(int lane, int l, int dir = rs::Forward, int speed = rs::kDefaultSpeed) { cfgs.push_back({ lane, l, dir, speed }); return *this; }
};

rs::Settings makeSettings(const Spec& s) {
    rs::Settings st;
    st.rate = s.rate; st.feel = s.feel; st.swing = s.swing; st.gate = s.gate;
    st.scale = s.scale; st.root = s.root; st.octaveOffset = s.oct; st.transpose = s.trans;
    st.humanizeVel = s.humV; st.humanizeTime = s.humT; st.seed = s.seed;
    st.ccAOn = s.ccA; st.ccBOn = s.ccB;
    return st;
}

rs::RiffSettings makeRiff(const Spec& s) {
    rs::RiffSettings r;
    r.style = s.style; r.length = s.len; r.density = s.dens; r.repeat = s.rep; r.leap = s.leap; r.contour = s.contour;
    r.rangeLow = s.lo; r.rangeHigh = s.hi; r.octaveJump = s.octj; r.accent = s.acc; r.velVar = s.velvar;
    r.velBase = s.velbase; r.lengthVar = s.lenvar; r.slide = s.slide; r.tie = s.tie; r.ratchet = s.ratchet;
    r.chanceVar = s.chvar; r.downbeat = s.down; r.seed = s.seed;
    return r;
}

V makeValues(const Spec& s) {
    auto b = [](bool x) { return x ? 1.f : 0.f; };
    V v {
        { ids::rate, (float) s.rate }, { ids::feel, (float) s.feel }, { ids::swing, s.swing }, { ids::gate, s.gate },
        { ids::scale, (float) s.scale }, { ids::root, (float) s.root }, { ids::octave, (float) s.oct },
        { ids::transpose, (float) s.trans }, { ids::humVel, s.humV }, { ids::humTime, s.humT },
        { ids::seed, (float) (s.seed % 9999u + 1u) }, { ids::ccAOn, b(s.ccA) }, { ids::ccBOn, b(s.ccB) },
        { ids::riffStyle, (float) s.style }, { ids::riffLength, (float) s.len }, { ids::riffDensity, s.dens },
        { ids::riffRepeat, s.rep }, { ids::riffLeap, s.leap }, { ids::riffContour, s.contour },
        { ids::riffLow, (float) s.lo }, { ids::riffHigh, (float) s.hi }, { ids::riffOctave, s.octj },
        { ids::riffAccent, s.acc }, { ids::riffVelVar, s.velvar }, { ids::riffVel, (float) s.velbase },
        { ids::riffLenVar, s.lenvar }, { ids::riffSlide, s.slide }, { ids::riffTie, s.tie },
        { ids::riffRatchet, s.ratchet }, { ids::riffChanceVar, s.chvar }, { ids::riffDownbeat, b(s.down) },
        { ids::synthWave, (float) s.wave }, { ids::synthCutoff, s.cut }, { ids::synthRes, s.res },
        { ids::synthEnv, s.env }, { ids::synthDecay, s.decay }, { ids::synthGlide, s.glide } };
    if (s.euP >= 0) { v.push_back({ ids::euclidPulses, (float) s.euP }); v.push_back({ ids::euclidRot, (float) s.euR }); }
    else { v.push_back({ ids::euclidPulses, 0.f }); v.push_back({ ids::euclidRot, 0.f }); }
    return v;
}

rs::Pattern makePattern(const Spec& s) {
    rs::Pattern p;
    const rs::Settings st = makeSettings(s);
    rs::generateRiff(p, makeRiff(s), st);
    for (auto& c : s.cfgs) {
        if (c[0] < 0 || c[0] >= rs::NumLanes) continue;
        auto& cfg = p.cfg[(size_t) c[0]];
        cfg.length = juce::jlimit(1, rs::kMaxSteps, c[1]);
        cfg.direction = juce::jlimit(0, (int) rs::NumDirections - 1, c[2]);
        cfg.speed = juce::jlimit(0, rs::kNumSpeeds - 1, c[3]);
    }
    if (s.euP >= 0) rs::applyEuclid(p, s.euP, s.euR);
    return p;
}
} // namespace

const std::vector<PresetManager::Entry>& PresetManager::factory() {
    static const std::vector<Entry> list = [] {
        std::vector<Spec> S;
        auto add = [&](Spec s) { S.push_back(std::move(s)); };
        // scale idx: 1 Major 2 Dorian 3 Phrygian 4 Lydian 5 NatMinor 6 Mixolydian 8 HarmMinor 9 MelMinor
        // 10 MajPent 11 MinPent 12 Blues 13 Whole 15 PhrygDom 18 Hirajoshi 19 In-Sen 21 LydDom
        // rate: 0 1/4 1 1/8 2 1/16 3 1/32   wave: 0 Saw 1 Square 2 Pulse 3 Triangle   riff: 0 Rand 1 Walk 2 Chord 3 Motif 4 Bass

        // ---------------- Bass ----------------
        add(Spec("Sub Pressure", "Bass").Sc(5, 0).Rt(2, 0, 0.f, 0.8f).Oc(-2).Ri(4, 16, 0.6f, 0.45f, 0.1f, 0.f).Rg(-3, 4, 0.05f).Vl(0.3f, 0.2f, 100).Sd(11).Sy(0, 0.25f, 0.2f, 0.3f, 0.35f, 0.2f));
        add(Spec("Rolling Low End", "Bass").Sc(2, 2).Rt(2, 0, 0.f, 0.6f).Oc(-2).Ri(4, 16, 0.85f, 0.4f, 0.15f, 0.f).Rg(-2, 5, 0.1f).Vl(0.3f, 0.25f, 98).Sd(23).Sy(1, 0.3f, 0.25f, 0.35f, 0.3f, 0.2f));
        add(Spec("Dub Foundation", "Bass").Sc(5, 7).Rt(1, 0, 0.f, 1.1f).Oc(-2).Ri(4, 16, 0.45f, 0.3f, 0.1f, 0.f).Rg(-2, 3, 0.05f).Vl(0.2f, 0.15f, 105).Ex(0.2f, 0.05f, 0.3f, 0.f, 0.f).Sd(5).Sy(3, 0.35f, 0.1f, 0.2f, 0.6f, 0.2f));
        add(Spec("Octave Pump", "Bass").Sc(11, 4).Rt(2, 0, 0.f, 0.55f).Oc(-2).Ri(4, 16, 0.9f, 0.4f, 0.1f, 0.f).Rg(0, 3, 0.6f).Vl(0.4f, 0.2f, 100).Sd(31).Sy(0, 0.3f, 0.3f, 0.45f, 0.25f, 0.2f));
        add(Spec("Glide Bass", "Bass").Sc(5, 9).Rt(2, 0, 0.f, 0.9f).Oc(-2).Ri(4, 16, 0.75f, 0.25f, 0.2f, 0.f).Rg(-3, 5, 0.1f).Ex(0.4f, 0.5f, 0.15f, 0.f, 0.f).Sd(42).Sy(0, 0.3f, 0.35f, 0.35f, 0.4f, 0.6f));
        add(Spec("Funk Thumb", "Bass").Sc(6, 9).Rt(2, 0, 0.2f, 0.5f).Oc(-2).Hu(0.25f, 0.15f).Ri(4, 16, 0.7f, 0.2f, 0.3f, 0.f).Rg(-2, 6, 0.3f).Vl(0.5f, 0.3f, 95).Sd(8).Sy(2, 0.4f, 0.3f, 0.5f, 0.2f, 0.15f));
        add(Spec("Seven Against Sixteen", "Bass").Sc(3, 1).Rt(2, 0, 0.f, 0.7f).Oc(-2).Ri(4, 16, 0.7f, 0.3f, 0.2f, 0.f).Rg(-3, 4, 0.12f).Sd(77).Sy(0, 0.35f, 0.4f, 0.5f, 0.3f, 0.2f).Cf(rs::Pitch, 7).Cc(false, true));
        add(Spec("Half-Time Grind", "Bass").Sc(8, 5).Rt(1, 0, 0.f, 0.9f).Oc(-2).Ri(4, 8, 0.7f, 0.3f, 0.2f, 0.f).Rg(-3, 4, 0.08f).Vl(0.4f, 0.2f, 105).Sd(64).Sy(0, 0.3f, 0.3f, 0.4f, 0.4f, 0.2f));

        // ---------------- Lead ----------------
        add(Spec("Skyline", "Lead").Sc(10, 0).Rt(2, 0, 0.f, 0.9f).Oc(1).Ri(1, 16, 0.75f, 0.1f, 0.3f, 0.2f).Rg(0, 9, 0.1f).Vl(0.3f, 0.3f, 95).Ex(0.4f, 0.2f, 0.15f, 0.f, 0.f).Sd(101).Sy(0, 0.65f, 0.25f, 0.35f, 0.5f, 0.35f));
        add(Spec("Neon Run", "Lead").Sc(5, 9).Rt(2, 0, 0.f, 0.8f).Oc(1).Ri(3, 16, 0.8f, 0.15f, 0.35f, 0.f).Rg(-2, 10, 0.1f).Vl(0.35f, 0.3f, 98).Sd(102).Sy(2, 0.7f, 0.3f, 0.3f, 0.4f, 0.3f));
        add(Spec("Glass Cathedral", "Lead").Sc(4, 5).Rt(1, 0, 0.f, 1.4f).Oc(1).Ri(1, 16, 0.5f, 0.1f, 0.3f, 0.1f).Rg(0, 8, 0.15f).Vl(0.2f, 0.2f, 85).Ex(0.3f, 0.1f, 0.3f, 0.f, 0.f).Sd(103).Sy(3, 0.6f, 0.15f, 0.2f, 0.7f, 0.3f));
        add(Spec("Desert Wind", "Lead").Sc(15, 2).Rt(2, 0, 0.1f, 0.9f).Oc(1).Ri(1, 16, 0.65f, 0.1f, 0.2f, 0.f).Rg(-1, 8, 0.05f).Ex(0.3f, 0.4f, 0.2f, 0.f, 0.f).Sd(104).Sy(1, 0.5f, 0.35f, 0.3f, 0.45f, 0.5f));
        add(Spec("Winding Staircase", "Lead").Sc(2, 7).Rt(2, 0, 0.f, 0.85f).Oc(1).Ri(1, 12, 0.85f, 0.05f, 0.1f, 0.5f).Rg(-1, 10, 0.05f).Vl(0.3f, 0.25f, 95).Sd(105).Sy(0, 0.6f, 0.3f, 0.4f, 0.4f, 0.3f));
        add(Spec("Falling Stars", "Lead").Sc(10, 7).Rt(1, 0, 0.f, 1.1f).Oc(1).Ri(1, 16, 0.5f, 0.1f, 0.25f, -0.6f).Rg(-2, 9, 0.1f).Vl(0.25f, 0.25f, 90).Sd(106).Sy(3, 0.55f, 0.2f, 0.3f, 0.6f, 0.3f));
        add(Spec("Chiptune Hero", "Lead").Sc(1, 0).Rt(3, 0, 0.f, 0.6f).Oc(1).Ri(3, 16, 0.85f, 0.2f, 0.4f, 0.f).Rg(0, 10, 0.2f).Vl(0.4f, 0.1f, 100).Ex(0.1f, 0.f, 0.05f, 0.12f, 0.f).Sd(107).Sy(1, 0.8f, 0.1f, 0.1f, 0.2f, 0.f));
        add(Spec("Phrygian Cry", "Lead").Sc(3, 4).Rt(2, 0, 0.f, 0.95f).Oc(0).Ri(3, 14, 0.7f, 0.15f, 0.25f, 0.f).Rg(-2, 7, 0.1f).Ex(0.4f, 0.5f, 0.25f, 0.f, 0.f).Sd(108).Sy(0, 0.55f, 0.4f, 0.35f, 0.5f, 0.6f).Cf(rs::Pitch, 11));

        // ---------------- Arp ----------------
        add(Spec("Crystal Climb", "Arp").Sc(1, 0).Rt(2, 0, 0.f, 0.6f).Oc(0).Ri(2, 8, 1.f, 0.f, 0.1f, 0.7f).Rg(0, 9, 0.f).Vl(0.2f, 0.1f, 95).Ex(0.1f, 0.f, 0.f, 0.f, 0.f).Sd(201).Sy(2, 0.6f, 0.2f, 0.4f, 0.25f, 0.f));
        add(Spec("Minor Cascade", "Arp").Sc(5, 9).Rt(2, 0, 0.f, 0.55f).Oc(0).Ri(2, 8, 1.f, 0.f, 0.1f, -0.7f).Rg(-2, 9, 0.f).Vl(0.2f, 0.1f, 95).Ex(0.1f, 0.f, 0.f, 0.f, 0.f).Sd(202).Sy(0, 0.55f, 0.25f, 0.4f, 0.25f, 0.f));
        add(Spec("Trance Gate", "Arp").Sc(5, 5).Rt(3, 0, 0.f, 0.5f).Oc(0).Ri(2, 16, 1.f, 0.05f, 0.2f, 0.f).Rg(0, 7, 0.3f).Vl(0.25f, 0.15f, 98).Ex(0.05f, 0.f, 0.f, 0.f, 0.f).Sd(203).Sy(0, 0.7f, 0.3f, 0.45f, 0.2f, 0.f));
        add(Spec("Triplet Fountain", "Arp").Sc(4, 7).Rt(1, 1, 0.f, 0.7f).Oc(0).Ri(2, 12, 0.95f, 0.f, 0.15f, 0.2f).Rg(0, 9, 0.1f).Vl(0.2f, 0.15f, 92).Sd(204).Sy(3, 0.6f, 0.2f, 0.3f, 0.35f, 0.f));
        add(Spec("Pendulum", "Arp").Sc(2, 2).Rt(2, 0, 0.f, 0.6f).Oc(0).Ri(2, 10, 1.f, 0.f, 0.1f, 0.f).Rg(0, 7, 0.1f).Sd(205).Sy(2, 0.6f, 0.25f, 0.4f, 0.3f, 0.f).Cf(rs::Trig, 10, rs::PingPong).Cf(rs::Pitch, 10, rs::PingPong));
        add(Spec("Odd Orbit", "Arp").Sc(9, 3).Rt(2, 0, 0.f, 0.6f).Oc(0).Ri(2, 16, 0.95f, 0.05f, 0.15f, 0.f).Rg(0, 9, 0.1f).Sd(206).Sy(0, 0.55f, 0.3f, 0.4f, 0.3f, 0.f).Cf(rs::Pitch, 5).Cf(rs::Octave, 3).Cf(rs::Velocity, 7));
        add(Spec("Shimmer Ladder", "Arp").Sc(10, 2).Rt(3, 0, 0.f, 0.45f).Oc(1).Ri(2, 16, 0.9f, 0.05f, 0.1f, 0.4f).Rg(0, 9, 0.2f).Vl(0.2f, 0.2f, 85).Hu(0.2f, 0.f).Sd(207).Sy(3, 0.7f, 0.15f, 0.25f, 0.3f, 0.f));
        add(Spec("Wide Open Arp", "Arp").Sc(1, 7).Rt(2, 0, 0.1f, 0.7f).Oc(0).Ri(2, 12, 0.9f, 0.f, 0.3f, 0.f).Rg(-4, 11, 0.25f).Sd(208).Sy(0, 0.5f, 0.2f, 0.35f, 0.35f, 0.f).Cc(true, false));

        // ---------------- Acid ----------------
        add(Spec("Rubber Squelch", "Acid").Sc(11, 0).Rt(2, 0, 0.f, 0.6f).Oc(-1).Ri(4, 16, 0.85f, 0.2f, 0.3f, 0.f).Rg(0, 5, 0.3f).Vl(0.45f, 0.25f, 95).Ex(0.2f, 0.4f, 0.1f, 0.f, 0.f).Sd(301).Sy(0, 0.3f, 0.75f, 0.7f, 0.25f, 0.4f));
        add(Spec("Resonant Crawler", "Acid").Sc(12, 4).Rt(2, 0, 0.f, 0.7f).Oc(-1).Ri(4, 16, 0.8f, 0.3f, 0.25f, 0.f).Rg(0, 6, 0.25f).Vl(0.4f, 0.25f, 95).Ex(0.2f, 0.5f, 0.1f, 0.f, 0.f).Sd(302).Sy(0, 0.25f, 0.8f, 0.75f, 0.3f, 0.5f).Cc(false, true));
        add(Spec("Chemical Slide", "Acid").Sc(0, 2).Rt(2, 0, 0.f, 0.8f).Oc(-1).Ri(4, 16, 0.8f, 0.15f, 0.2f, 0.f).Rg(0, 12, 0.35f).Vl(0.4f, 0.25f, 100).Ex(0.2f, 0.6f, 0.1f, 0.f, 0.f).Sd(303).Sy(1, 0.28f, 0.7f, 0.65f, 0.3f, 0.7f));
        add(Spec("Tweak Machine", "Acid").Sc(11, 7).Rt(2, 0, 0.1f, 0.55f).Oc(-1).Ri(4, 15, 0.85f, 0.25f, 0.3f, 0.f).Rg(0, 5, 0.3f).Vl(0.5f, 0.3f, 100).Ex(0.2f, 0.35f, 0.05f, 0.1f, 0.15f).Sd(304).Sy(0, 0.3f, 0.8f, 0.8f, 0.2f, 0.4f).Cf(rs::Pitch, 15).Cc(false, true));
        add(Spec("Bleep Dungeon", "Acid").Sc(3, 0).Rt(2, 0, 0.f, 0.5f).Oc(-1).Ri(4, 16, 0.7f, 0.3f, 0.2f, 0.f).Rg(0, 4, 0.2f).Vl(0.4f, 0.2f, 98).Ex(0.2f, 0.3f, 0.05f, 0.05f, 0.f).Sd(305).Sy(2, 0.3f, 0.65f, 0.6f, 0.2f, 0.3f));
        add(Spec("Warehouse 303", "Acid").Sc(11, 9).Rt(2, 0, 0.f, 0.65f).Oc(-1).Ri(4, 16, 0.9f, 0.2f, 0.25f, 0.f).Rg(0, 5, 0.3f).Vl(0.5f, 0.25f, 100).Ex(0.15f, 0.45f, 0.08f, 0.f, 0.f).Sd(306).Sy(0, 0.27f, 0.78f, 0.7f, 0.28f, 0.45f));

        // ---------------- Pluck ----------------
        add(Spec("Marimba Dust", "Pluck").Sc(10, 0).Rt(2, 0, 0.1f, 0.35f).Oc(1).Ri(1, 16, 0.6f, 0.05f, 0.35f, 0.f).Rg(0, 9, 0.15f).Vl(0.3f, 0.3f, 95).Ex(0.1f, 0.f, 0.f, 0.f, 0.f).Sd(401).Sy(3, 0.6f, 0.1f, 0.5f, 0.1f, 0.f));
        add(Spec("Koto Garden", "Pluck").Sc(18, 2).Rt(1, 0, 0.f, 0.5f).Oc(1).Ri(3, 16, 0.55f, 0.05f, 0.3f, 0.f).Rg(0, 8, 0.1f).Vl(0.3f, 0.3f, 90).Hu(0.15f, 0.1f).Sd(402).Sy(2, 0.55f, 0.15f, 0.55f, 0.2f, 0.f));
        add(Spec("Rubber Band", "Pluck").Sc(11, 4).Rt(2, 0, 0.f, 0.3f).Oc(0).Ri(1, 16, 0.65f, 0.15f, 0.3f, 0.f).Rg(-2, 6, 0.2f).Vl(0.35f, 0.25f, 95).Sd(403).Sy(0, 0.45f, 0.3f, 0.6f, 0.08f, 0.f));
        add(Spec("Glass Drops", "Pluck").Sc(13, 0).Rt(2, 0, 0.f, 0.3f).Oc(1).Ri(0, 16, 0.5f, 0.f, 0.4f, 0.f).Rg(0, 9, 0.2f).Vl(0.2f, 0.3f, 85).Sd(404).Sy(3, 0.7f, 0.1f, 0.3f, 0.12f, 0.f));
        add(Spec("Dry Pizzicato", "Pluck").Sc(2, 9).Rt(2, 0, 0.15f, 0.25f).Oc(0).Ri(1, 16, 0.6f, 0.1f, 0.3f, 0.f).Rg(-2, 7, 0.1f).Vl(0.35f, 0.3f, 95).Sd(405).Sy(1, 0.4f, 0.2f, 0.5f, 0.05f, 0.f));
        add(Spec("Harp Gliss", "Pluck").Sc(4, 0).Rt(3, 0, 0.f, 0.5f).Oc(1).Ri(2, 16, 0.85f, 0.f, 0.1f, 0.6f).Rg(-2, 11, 0.1f).Vl(0.15f, 0.2f, 80).Hu(0.2f, 0.1f).Sd(406).Sy(3, 0.65f, 0.12f, 0.4f, 0.2f, 0.f));

        // ---------------- Techno ----------------
        add(Spec("Offbeat Stab", "Techno").Sc(5, 0).Rt(2, 0, 0.f, 0.35f).Oc(0).Ri(4, 16, 0.4f, 0.6f, 0.1f, 0.f).Rg(0, 3, 0.1f).Vl(0.3f, 0.2f, 105).Sd(501).Sy(0, 0.4f, 0.35f, 0.5f, 0.15f, 0.f).Eu(4, 2));
        add(Spec("Driving Pulse", "Techno").Sc(5, 2).Rt(2, 0, 0.f, 0.5f).Oc(-1).Ri(4, 16, 1.f, 0.55f, 0.05f, 0.f).Rg(0, 3, 0.15f).Vl(0.35f, 0.2f, 100).Sd(502).Sy(0, 0.35f, 0.4f, 0.55f, 0.2f, 0.f).Cc(false, true));
        add(Spec("Dark Room", "Techno").Sc(3, 0).Rt(2, 0, 0.f, 0.6f).Oc(-1).Ri(4, 16, 0.5f, 0.4f, 0.1f, 0.f).Rg(0, 4, 0.2f).Vl(0.3f, 0.25f, 100).Sd(503).Sy(0, 0.3f, 0.5f, 0.45f, 0.3f, 0.2f).Eu(7, 0));
        add(Spec("Warehouse Loop", "Techno").Sc(5, 7).Rt(2, 0, 0.f, 0.45f).Oc(-1).Ri(4, 16, 0.8f, 0.5f, 0.1f, 0.f).Rg(0, 4, 0.25f).Vl(0.4f, 0.2f, 100).Sd(504).Sy(2, 0.35f, 0.45f, 0.5f, 0.2f, 0.f).Cf(rs::Pitch, 12).Cf(rs::Velocity, 16));
        add(Spec("Rave Stabs", "Techno").Sc(8, 9).Rt(2, 0, 0.f, 0.3f).Oc(0).Ri(2, 16, 0.5f, 0.2f, 0.2f, 0.f).Rg(0, 4, 0.1f).Vl(0.4f, 0.2f, 110).Sd(505).Sy(0, 0.5f, 0.3f, 0.5f, 0.15f, 0.f).Eu(5, 1));
        add(Spec("Peak Hour", "Techno").Sc(5, 10).Rt(3, 0, 0.f, 0.5f).Oc(-1).Ri(4, 16, 0.9f, 0.55f, 0.1f, 0.f).Rg(0, 3, 0.2f).Vl(0.3f, 0.2f, 100).Ex(0.2f, 0.1f, 0.05f, 0.12f, 0.f).Sd(506).Sy(0, 0.4f, 0.4f, 0.55f, 0.2f, 0.f).Cc(false, true));

        // ---------------- Ambient ----------------
        add(Spec("Slow Tide", "Ambient").Sc(4, 5).Rt(0, 0, 0.f, 2.f).Oc(0).Ri(1, 8, 0.6f, 0.1f, 0.2f, 0.f).Rg(-2, 8, 0.1f).Vl(0.1f, 0.2f, 70).Ex(0.3f, 0.3f, 0.45f, 0.f, 0.f).Hu(0.3f, 0.2f).Sd(601).Sy(3, 0.45f, 0.15f, 0.2f, 0.95f, 0.6f));
        add(Spec("Floating Glass", "Ambient").Sc(13, 0).Rt(1, 0, 0.f, 1.8f).Oc(1).Ri(1, 12, 0.45f, 0.1f, 0.3f, 0.f).Rg(0, 8, 0.2f).Vl(0.1f, 0.3f, 65).Ex(0.3f, 0.2f, 0.4f, 0.f, 0.2f).Hu(0.3f, 0.25f).Sd(602).Sy(3, 0.5f, 0.2f, 0.25f, 0.9f, 0.5f));
        add(Spec("Moon Garden", "Ambient").Sc(18, 9).Rt(1, 0, 0.f, 1.6f).Oc(0).Ri(1, 16, 0.4f, 0.05f, 0.25f, 0.f).Rg(-2, 7, 0.1f).Vl(0.15f, 0.25f, 70).Ex(0.3f, 0.2f, 0.3f, 0.f, 0.2f).Hu(0.25f, 0.2f).Sd(603).Sy(3, 0.4f, 0.2f, 0.25f, 0.85f, 0.5f).Cf(rs::Pitch, 7));
        add(Spec("Drifting Orbit", "Ambient").Sc(2, 2).Rt(0, 0, 0.f, 1.5f).Oc(0).Ri(2, 6, 0.7f, 0.f, 0.2f, 0.f).Rg(-2, 9, 0.2f).Vl(0.1f, 0.2f, 72).Ex(0.2f, 0.f, 0.5f, 0.f, 0.f).Sd(604).Sy(0, 0.35f, 0.1f, 0.15f, 1.f, 0.6f).Cf(rs::Pitch, 5).Cc(true, false));
        add(Spec("Aurora Veil", "Ambient").Sc(4, 7).Rt(1, 2, 0.f, 1.8f).Oc(1).Ri(1, 14, 0.4f, 0.1f, 0.3f, 0.2f).Rg(0, 9, 0.15f).Vl(0.1f, 0.25f, 66).Ex(0.3f, 0.3f, 0.4f, 0.f, 0.2f).Hu(0.3f, 0.3f).Sd(605).Sy(3, 0.55f, 0.15f, 0.25f, 0.9f, 0.5f));
        add(Spec("Deep Fog", "Ambient").Sc(3, 5).Rt(0, 0, 0.f, 2.f).Oc(-1).Ri(1, 8, 0.5f, 0.2f, 0.15f, 0.f).Rg(-2, 5, 0.05f).Vl(0.1f, 0.2f, 75).Ex(0.2f, 0.3f, 0.5f, 0.f, 0.f).Hu(0.2f, 0.2f).Sd(606).Sy(0, 0.25f, 0.15f, 0.1f, 1.f, 0.7f));

        // ---------------- Rhythm ----------------
        add(Spec("Five Of Sixteen", "Rhythm").Sc(11, 0).Rt(2, 0, 0.f, 0.4f).Oc(0).Ri(0, 16, 1.f, 0.4f, 0.2f, 0.f).Rg(0, 3, 0.2f).Vl(0.4f, 0.3f, 100).Sd(701).Sy(2, 0.5f, 0.3f, 0.5f, 0.15f, 0.f).Eu(5, 0));
        add(Spec("Seven Of Twelve", "Rhythm").Sc(11, 2).Rt(2, 0, 0.f, 0.4f).Oc(0).Ri(0, 12, 1.f, 0.3f, 0.3f, 0.f).Rg(0, 4, 0.2f).Vl(0.4f, 0.3f, 100).Sd(702).Sy(1, 0.5f, 0.3f, 0.5f, 0.15f, 0.f).Eu(7, 0));
        add(Spec("Nine Of Sixteen", "Rhythm").Sc(12, 7).Rt(2, 0, 0.1f, 0.4f).Oc(0).Ri(0, 16, 1.f, 0.3f, 0.3f, 0.f).Rg(0, 4, 0.2f).Vl(0.45f, 0.3f, 100).Sd(703).Sy(0, 0.45f, 0.3f, 0.5f, 0.15f, 0.f).Eu(9, 3));
        add(Spec("Polymeter Weave", "Rhythm").Sc(10, 0).Rt(2, 0, 0.f, 0.45f).Oc(0).Ri(0, 16, 0.75f, 0.2f, 0.3f, 0.f).Rg(0, 5, 0.15f).Sd(704).Sy(2, 0.55f, 0.25f, 0.45f, 0.15f, 0.f).Eu(7, 0).Cf(rs::Trig, 16).Cf(rs::Pitch, 5).Cf(rs::Velocity, 3).Cf(rs::Octave, 9));
        add(Spec("Ratchet Gallop", "Rhythm").Sc(5, 4).Rt(2, 0, 0.f, 0.4f).Oc(-1).Ri(0, 16, 0.8f, 0.4f, 0.2f, 0.f).Rg(0, 3, 0.1f).Vl(0.4f, 0.3f, 100).Ex(0.2f, 0.f, 0.f, 0.35f, 0.f).Sd(705).Sy(0, 0.4f, 0.3f, 0.5f, 0.15f, 0.f).Eu(11, 0));
        add(Spec("Shuffle Skip", "Rhythm").Sc(6, 0).Rt(2, 1, 0.3f, 0.5f).Oc(0).Ri(0, 12, 0.8f, 0.3f, 0.3f, 0.f).Rg(0, 4, 0.2f).Hu(0.25f, 0.15f).Ex(0.3f, 0.f, 0.f, 0.f, 0.3f).Sd(706).Sy(2, 0.5f, 0.25f, 0.4f, 0.2f, 0.f).Cf(rs::Trig, 12, rs::Forward, 3));

        std::vector<Entry> L;
        for (auto& s : S) L.push_back({ s.name, s.cat, makeValues(s), makePattern(s) });
        return L;
    }();
    return list;
}

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& s, RiffStepProcessor& o, juce::UndoManager* u)
    : apvts(s), owner(o), undo(u) {
    rescanUser();
}

juce::File PresetManager::getUserFolder() const {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("RiffAndStep").getChildFile("Presets");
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
    auto files = getUserFolder().findChildFiles(juce::File::findFiles, false, "*.rsp");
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
        const auto& e = factory()[(size_t) index];
        resetAllToDefaults();
        applyValues(e.values);
        owner.setPattern(e.pattern, true);
    } else {
        loadUserFile(getUserFolder().getChildFile(names[index] + ".rsp"));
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
    rs::Pattern pat;
    if (pat.fromString(xml->getStringAttribute("pattern").toStdString()))
        owner.setPattern(pat, true);
}

bool PresetManager::saveUser(const juce::String& rawName) {
    auto name = juce::File::createLegalFileName(rawName.trim());
    if (name.isEmpty()) return false;
    if (getNames().indexOf(name) >= 0 && isFactory(getNames().indexOf(name))) name += " User";
    auto dir = getUserFolder();
    if (!dir.createDirectory()) return false;
    juce::XmlElement xml("RSPreset");
    xml.setAttribute("presetName", name);
    xml.setAttribute("pattern", juce::String(owner.getPattern().toString()));
    for (auto* p : apvts.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p)) {
            if (isRouting(r->paramID)) continue;
            auto* e = xml.createNewChildElement("P");
            e->setAttribute("id", r->paramID);
            e->setAttribute("value", (double) r->convertFrom0to1(r->getValue()));
        }
    if (!xml.writeTo(dir.getChildFile(name + ".rsp"))) return false;
    currentName = name;
    rescanUser();
    return true;
}

bool PresetManager::deleteUser(const juce::String& name) {
    if (!userNames.contains(name)) return false;
    const bool ok = getUserFolder().getChildFile(name + ".rsp").deleteFile();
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
    slotPattern[slot] = owner.getPattern();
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
    owner.setPattern(slotPattern[slot], true);
}

void PresetManager::writeExtra(juce::XmlElement& parent) const {
    auto* meta = parent.createNewChildElement("RSMeta");
    meta->setAttribute("presetName", currentName);
    meta->setAttribute("currentSlot", currentSlot);
    for (int i = 0; i < 2; ++i)
        if (slotValid[i]) {
            auto* se = meta->createNewChildElement(i == 0 ? "SlotA" : "SlotB");
            se->setAttribute("pattern", juce::String(slotPattern[i].toString()));
            if (auto x = slots[i].createXml()) se->addChildElement(x.release());
        }
}

void PresetManager::readExtra(juce::XmlElement& parent) {
    if (auto* meta = parent.getChildByName("RSMeta")) {
        setCurrentName(meta->getStringAttribute("presetName", "Init"));
        currentSlot = juce::jlimit(0, 1, meta->getIntAttribute("currentSlot", 0));
        for (int i = 0; i < 2; ++i) {
            slots[i] = {};
            slotValid[i] = false;
            if (auto* s = meta->getChildByName(i == 0 ? "SlotA" : "SlotB"))
                if (auto* inner = s->getFirstChildElement()) {
                    slots[i] = juce::ValueTree::fromXml(*inner);
                    rs::Pattern pat;
                    if (pat.fromString(s->getStringAttribute("pattern").toStdString())) slotPattern[i] = pat;
                    slotValid[i] = slots[i].isValid();
                }
        }
        parent.removeChildElement(meta, true);
    }
}
