#include "Presets.h"
#include "Params.h"
#include "Engine/ChordEngine.h"
#include "Engine/MapIO.h"

namespace {
using V = std::vector<std::pair<juce::String, float>>;
V operator+(V a, const V& b) { a.insert(a.end(), b.begin(), b.end()); return a; }

// Routing / personal settings that presets never touch.
bool isRouting(const juce::String& id) {
    return id == ids::outChannel || id == ids::midiOut || id == ids::exportBars || id == ids::synthOn || id == ids::synthVol
        || id == ids::keyRoot || id == ids::trigLow || id == ids::trigHigh || id == ids::ksOn || id == ids::ksBase
        || id == ids::passThru || id == ids::scaleLock || id == ids::hold || id == ids::audition;
}

// 16-char rhythm string -> groove lanes. '.' off, 'X' accent, 'x' normal, 'g' ghost, '-' tie
V rhythm(const char* s) {
    V v;
    int n = 0; int last = -1;
    for (int i = 0; i < 16 && s[i]; ++i) {
        const char c = s[i]; const auto k = juce::String(i);
        bool on = true; float vel = 1.f; int len = 1;
        if (c == '.') on = false;
        else if (c == '-') { on = false; if (last >= 0) { for (auto& kv : v) if (kv.first == "gLen" + juce::String(last)) kv.second = juce::jmin(8.f, kv.second + 1.f); } }
        else if (c == 'x') vel = 0.8f; else if (c == 'g') vel = 0.45f;
        if (on) last = i;
        v.push_back({ "gOn" + k, on ? 1.f : 0.f }); v.push_back({ "gVel" + k, vel }); v.push_back({ "gLen" + k, (float) len });
        n = i + 1;
    }
    (void) n;
    return v;
}
// arp lane pattern: '.' rest, 'x' on, 'X' accent, 'g' ghost
V arpLane(const char* s, float gate = 1.f) {
    V v;
    for (int i = 0; i < 16 && s[i]; ++i) {
        const char c = s[i]; const auto k = juce::String(i);
        v.push_back({ "aOn" + k, c == '.' ? 0.f : 1.f });
        v.push_back({ "aVel" + k, c == 'X' ? 1.f : (c == 'g' ? 0.35f : 0.75f) });
        v.push_back({ "aGate" + k, gate });
    }
    return v;
}
V progression(const std::string& tokens, int beats = 4) {
    V v; int n = 0; std::string cur;
    auto flush = [&] {
        if (cur.empty() || n >= ce::kMaxProgSlots) return;
        int off = 0, type = 0;
        if (!ce::parseNumeral(cur, off, type)) { off = 0; type = 0; }
        const auto k = juce::String(n);
        v.push_back({ "pRoot" + k, (float) off }); v.push_back({ "pType" + k, (float) (type + 1) });
        v.push_back({ "pBeats" + k, (float) beats }); v.push_back({ "pInv" + k, 0.f });
        ++n; cur.clear();
    };
    for (char c : tokens) { if (c == ' ') flush(); else cur += c; }
    flush();
    v.push_back({ ids::progLen, (float) n });
    return v;
}
const char *SRC = ids::source, *STY = ids::style, *SCL = ids::scale, *KIND = ids::chordKind, *INV = ids::inversion, *SPR = ids::spread,
           *OCT = ids::octave, *BASS = ids::bass, *VL = ids::voiceLead, *HV = ids::humVel, *HT = ids::humTime;
const char *SMS = ids::strumMs, *SDIR = ids::strumDir, *SCRV = ids::strumCurve, *WAVE = ids::synthWave, *CUT = ids::synthCutoff,
           *ATK = ids::synthAttack, *REL = ids::synthRelease;
const char *APAT = ids::arpPattern, *ARATE = ids::arpRate, *AFEEL = ids::arpFeel, *AOCT = ids::arpOctaves, *AGATE = ids::arpGate,
           *ASW = ids::arpSwing, *AHUM = ids::arpHum, *ALEN = ids::arpLen;
const char *GRATE = ids::gvRate, *GGATE = ids::gvGate, *GSW = ids::gvSwing, *PMODE = ids::progMode;
}

const std::vector<PresetManager::Entry>& PresetManager::factory() {
    static const std::vector<Entry> list = [] {
        std::vector<Entry> L;
        auto P = [&](const char* cat, const char* name, V v, int mapSet = -1) { L.push_back({ name, cat, std::move(v), mapSet }); };

        P("Basic", "Init", { {SRC,1}, {STY,0}, {KIND,0}, {SCL,0} });

        // ---- Scale keys: white keys = diatonic chords, black keys = borrowed chords ----
        P("Scale Keys", "Pop Triads", { {SRC,1}, {STY,0}, {KIND,0}, {SCL,0}, {WAVE,1} });
        P("Scale Keys", "Cinematic 7ths", { {SRC,1}, {STY,0}, {KIND,1}, {SPR,1}, {BASS,1}, {WAVE,0}, {ATK,0.5f}, {REL,0.6f}, {CUT,0.5f} });
        P("Scale Keys", "Neo-Soul 9ths", { {SRC,1}, {STY,0}, {KIND,2}, {SPR,2}, {BASS,1}, {HV,0.2f}, {WAVE,1}, {CUT,0.45f} });
        P("Scale Keys", "Dreamy Add9", { {SRC,1}, {STY,0}, {KIND,7}, {SPR,1}, {WAVE,4}, {ATK,0.35f}, {REL,0.55f} });
        P("Scale Keys", "Power Rock", { {SRC,1}, {STY,0}, {KIND,9}, {BASS,1}, {OCT,0}, {WAVE,1}, {CUT,0.75f} });
        P("Scale Keys", "Sus Pads", { {SRC,1}, {STY,0}, {KIND,5}, {SPR,1}, {WAVE,0}, {ATK,0.55f}, {REL,0.7f}, {CUT,0.4f} });
        P("Scale Keys", "Jazz Drop 2", { {SRC,1}, {STY,0}, {KIND,1}, {SPR,2}, {BASS,2}, {WAVE,1}, {CUT,0.5f}, {HV,0.15f} });
        P("Scale Keys", "Gospel Open 9ths", { {SRC,1}, {STY,0}, {KIND,2}, {SPR,1}, {BASS,2}, {WAVE,3}, {CUT,0.6f} });
        P("Scale Keys", "Dark Minor 7ths", { {SRC,1}, {STY,0}, {KIND,1}, {SCL,1}, {BASS,1}, {WAVE,0}, {CUT,0.35f} });
        P("Scale Keys", "Dorian Lift", { {SRC,1}, {STY,0}, {KIND,1}, {SCL,4}, {SPR,1}, {WAVE,1} });
        P("Scale Keys", "Lydian Glow", { {SRC,1}, {STY,0}, {KIND,7}, {SCL,6}, {SPR,1}, {WAVE,4} });
        P("Scale Keys", "Phrygian Dread", { {SRC,1}, {STY,0}, {KIND,0}, {SCL,5}, {BASS,2}, {WAVE,0}, {CUT,0.3f} });
        P("Scale Keys", "Harmonic Minor Drama", { {SRC,1}, {STY,0}, {KIND,1}, {SCL,2}, {SPR,2}, {WAVE,0} });
        P("Scale Keys", "Mixolydian Rock", { {SRC,1}, {STY,0}, {KIND,0}, {SCL,7}, {BASS,1}, {WAVE,1}, {CUT,0.7f} });

        // ---- Strum ----
        P("Strum", "Acoustic Down", { {SRC,1}, {STY,1}, {KIND,0}, {SMS,45}, {SDIR,1}, {SCRV,0.2f}, {WAVE,2}, {HV,0.2f} });
        P("Strum", "Acoustic Alternate", { {SRC,1}, {STY,1}, {KIND,0}, {SMS,35}, {SDIR,2}, {WAVE,2}, {HV,0.25f}, {HT,0.2f} });
        P("Strum", "Harp Sweep", { {SRC,1}, {STY,1}, {KIND,2}, {SPR,1}, {SMS,220}, {SDIR,0}, {SCRV,0.5f}, {WAVE,4}, {REL,0.6f} });
        P("Strum", "Slow Rake", { {SRC,1}, {STY,1}, {KIND,1}, {SMS,120}, {SDIR,1}, {SCRV,-0.3f}, {WAVE,2} });
        P("Strum", "Gospel Roll", { {SRC,1}, {STY,1}, {KIND,2}, {SPR,2}, {SMS,90}, {SDIR,0}, {WAVE,3} });
        P("Strum", "Nylon Fingerstyle", { {SRC,1}, {STY,1}, {KIND,1}, {SMS,70}, {SDIR,3}, {WAVE,2}, {HV,0.3f}, {HT,0.3f} });

        // ---- Arp ----
        P("Arp", "Classic Up 1/16", { {SRC,1}, {STY,2}, {KIND,0}, {APAT,0}, {ARATE,2}, {AGATE,0.6f}, {WAVE,2} });
        P("Arp", "Up-Down 1/8", { {SRC,1}, {STY,2}, {KIND,1}, {APAT,2}, {ARATE,1}, {AGATE,0.8f}, {AOCT,2}, {WAVE,1} });
        P("Arp", "Trance Gate", V{ {SRC,1}, {STY,2}, {KIND,0}, {APAT,9}, {ARATE,2}, {AGATE,0.35f}, {WAVE,1}, {CUT,0.75f} } + arpLane("x.x.xxx.x.x.xxx.", 0.7f));
        P("Arp", "Pluck Cascade", { {SRC,1}, {STY,2}, {KIND,1}, {APAT,12}, {AOCT,2}, {ARATE,2}, {AGATE,0.5f}, {WAVE,2} });
        P("Arp", "Ambient Walk", { {SRC,1}, {STY,2}, {KIND,2}, {APAT,8}, {ARATE,1}, {AFEEL,1}, {AOCT,3}, {AGATE,1.2f}, {WAVE,4}, {REL,0.6f} });
        P("Arp", "Thumb Roll", { {SRC,1}, {STY,2}, {KIND,0}, {APAT,10}, {ARATE,2}, {AGATE,0.7f}, {WAVE,2} });
        P("Arp", "Converge Sparkle", { {SRC,1}, {STY,2}, {KIND,2}, {APAT,5}, {AOCT,3}, {ARATE,3}, {AGATE,0.5f}, {WAVE,4} });
        P("Arp", "Random Glitter", { {SRC,1}, {STY,2}, {KIND,2}, {APAT,7}, {AOCT,2}, {ARATE,2}, {AHUM,0.3f}, {AGATE,0.45f}, {WAVE,4} });
        P("Arp", "Triplet Flow", { {SRC,1}, {STY,2}, {KIND,1}, {APAT,4}, {ARATE,2}, {AFEEL,1}, {AGATE,0.8f}, {WAVE,1} });
        P("Arp", "Synthwave 1/16", V{ {SRC,1}, {STY,2}, {KIND,0}, {APAT,0}, {AOCT,2}, {ARATE,2}, {AGATE,0.5f}, {WAVE,1}, {CUT,0.65f}, {BASS,1} } + arpLane("XxxxXxxxXxxxXxxx"));
        P("Arp", "Pinky Climb", { {SRC,1}, {STY,2}, {KIND,1}, {APAT,11}, {ARATE,2}, {AGATE,0.6f}, {WAVE,2} });
        P("Arp", "Chord Stabs", V{ {SRC,1}, {STY,2}, {KIND,1}, {APAT,9}, {ARATE,2}, {AGATE,0.3f}, {WAVE,1} } + arpLane("x..x..x...x..x.."));
        P("Arp", "Reverse Down 1/16", { {SRC,1}, {STY,2}, {KIND,0}, {APAT,1}, {AOCT,2}, {ARATE,2}, {AGATE,0.55f}, {WAVE,2} });
        P("Arp", "Dotted 1/8 Echo", { {SRC,1}, {STY,2}, {KIND,0}, {APAT,0}, {ARATE,1}, {AFEEL,2}, {AGATE,0.7f}, {AOCT,2}, {WAVE,4} });
        P("Arp", "Swung Eighths", { {SRC,1}, {STY,2}, {KIND,1}, {APAT,2}, {ARATE,1}, {ASW,0.45f}, {AGATE,0.6f}, {WAVE,1} });

        // ---- Groove (chord rhythms) ----
        {
            const char* gnames[] = { "Sustain", "Half Notes", "Quarters", "Eighths", "Off-beat Stabs", "Reggae Skank", "Charleston", "Syncopated 3-3-2",
                                     "Gallop", "Heartbeat", "Pop Piano", "Ghost Stabs", "Lo-Fi Push", "Gospel Push", "Trap Bounce", "Build 16ths" };
            for (int i = 0; i < ce::numRhythmPresets(); ++i)
                P("Groove", gnames[i], V{ {SRC,1}, {STY,3}, {KIND, (i % 3 == 0) ? 1.f : 0.f}, {GRATE,2}, {GGATE,(i == 0 || i == 1) ? 1.f : 0.9f},
                                          {SMS, (i == 6 || i == 12) ? 25.f : 0.f}, {WAVE,1} } + rhythm(ce::rhythmPreset(i).steps));
        }

        // ---- Progressions (host transport drives the chords) ----
        {
            struct G { int genre; const char* label; int kind; int spread; int bass; int rhythm; int wave; };
            const G gs[] = { { 1, "Pop", 0, 0, 1, 10, 1 }, { 2, "Rock", 9, 0, 1, 2, 1 }, { 3, "Jazz", 1, 2, 2, 12, 1 }, { 4, "EDM", 0, 0, 1, 3, 1 },
                             { 5, "Lo-Fi", 1, 1, 1, 12, 3 }, { 6, "R&B", 2, 2, 1, 7, 1 }, { 7, "Cinematic", 1, 1, 2, 1, 0 },
                             { 8, "Dark", 0, 0, 2, 14, 0 }, { 9, "Gospel", 2, 1, 2, 13, 3 } };
            for (auto& g : gs)
                for (int minor = 0; minor < 2; ++minor) {
                    const std::string toks = ce::genreProgressionString(g.genre, minor == 1, 0);
                    const juce::String nm = juce::String(g.label) + (minor ? " Minor" : " Major");
                    V base { {SRC,2}, {PMODE,0}, {STY,0}, {SCL, minor ? 1.f : 0.f}, {KIND, (float) g.kind}, {SPR, (float) g.spread}, {BASS, (float) g.bass}, {WAVE, (float) g.wave} };
                    P("Progression", (nm + " Block").toRawUTF8(), base + progression(toks));
                    P("Progression", (nm + " Groove").toRawUTF8(), V{ {SRC,2}, {PMODE,0}, {STY,3}, {SCL, minor ? 1.f : 0.f}, {KIND, (float) g.kind}, {SPR, (float) g.spread},
                                                                     {BASS, (float) g.bass}, {WAVE, (float) g.wave}, {GRATE,2} } + rhythm(ce::rhythmPreset(g.rhythm).steps) + progression(toks));
                }
            P("Progression", "Pop Arp Lift", V{ {SRC,2}, {PMODE,0}, {STY,2}, {SCL,0}, {KIND,0}, {APAT,0}, {AOCT,2}, {ARATE,2}, {AGATE,0.55f}, {WAVE,2}, {BASS,1} } + progression("I V vi IV"));
            P("Progression", "Minor Strum Ballad", V{ {SRC,2}, {PMODE,0}, {STY,1}, {SCL,1}, {KIND,1}, {SMS,70}, {SDIR,1}, {WAVE,2} } + progression("i VI III VII"));
        }

        // ---- Gospel and future bass voicing modes (1.1) ----
        {
            const char* VM = ids::voiceMode;
            P("Gospel", "Gospel Praise 2-5-1", V{ {SRC,2}, {PMODE,0}, {STY,0}, {SCL,0}, {VM,1}, {WAVE,1}, {VL,1} } + progression("IVmaj7 iii7 ii7 V7"));
            P("Gospel", "Gospel Walk-Up", V{ {SRC,2}, {PMODE,0}, {STY,1}, {SCL,0}, {VM,1}, {SMS,45}, {WAVE,1}, {VL,1} } + progression("I iii7 IV V7"));
            P("Gospel", "Sunday Slow Hymn", V{ {SRC,2}, {PMODE,0}, {STY,0}, {SCL,0}, {VM,1}, {WAVE,4}, {REL,0.5f} } + progression("Imaj7 IVmaj7 ii7 V7", 8));
            P("Gospel", "Gospel Shout Stabs", V{ {SRC,2}, {PMODE,0}, {STY,3}, {SCL,0}, {VM,1}, {GRATE,2}, {GGATE,0.5f}, {WAVE,1} } + rhythm("x..x..x.x..x..x.") + progression("I7 IV7 I7 V7"));
            P("Gospel", "Minor Gospel Ballad", V{ {SRC,2}, {PMODE,0}, {STY,1}, {SCL,1}, {VM,1}, {SMS,70}, {WAVE,2} } + progression("i7 iv7 bVII7 bIIImaj7"));
            P("Gospel", "Gospel Keys Play", { {SRC,1}, {STY,0}, {SCL,0}, {KIND,1}, {ids::voiceMode,1}, {WAVE,1}, {VL,1} });
            P("Gospel", "Gospel Organ Swell", V{ {SRC,2}, {PMODE,0}, {STY,0}, {SCL,0}, {VM,1}, {WAVE,3}, {ATK,0.4f} } + progression("I IV V IV", 4));
            P("Future Bass", "Supersaw Lift", V{ {SRC,2}, {PMODE,0}, {STY,0}, {SCL,0}, {VM,2}, {WAVE,1}, {CUT,0.8f}, {VL,1} } + progression("Imaj7 V7 vi7 IVmaj7"));
            P("Future Bass", "Future Bass Chop", V{ {SRC,2}, {PMODE,0}, {STY,3}, {SCL,0}, {VM,2}, {GRATE,2}, {GGATE,0.45f}, {WAVE,1}, {CUT,0.85f} } + rhythm("x.x.x.xx.x.x.x.x") + progression("IVmaj7 V7 iii7 vi7"));
            P("Future Bass", "Emotional Minor Drop", V{ {SRC,2}, {PMODE,0}, {STY,0}, {SCL,1}, {VM,2}, {WAVE,1}, {CUT,0.7f} } + progression("i7 bVI bIII bVII"));
            P("Future Bass", "Glass Pad Wash", V{ {SRC,2}, {PMODE,0}, {STY,0}, {SCL,0}, {VM,2}, {WAVE,4}, {REL,0.7f}, {ATK,0.35f} } + progression("Imaj7 iii7 IVmaj7 V7", 8));
            P("Future Bass", "Arpeggio Rain", V{ {SRC,2}, {PMODE,0}, {STY,2}, {SCL,0}, {VM,2}, {APAT,0}, {ARATE,2}, {AOCT,1}, {AGATE,0.5f}, {WAVE,2} } + progression("vi7 IVmaj7 I V7"));
            P("Future Bass", "Future Bass Play", { {SRC,1}, {STY,0}, {SCL,0}, {KIND,1}, {ids::voiceMode,2}, {WAVE,1}, {VL,1} });
        }

        // ---- Chord map sets (manual source, keys C3..B3; other octaves reuse them) ----
        for (int i = 0; i < ce::numChordSets(); ++i)
            P("Chord Map", (juce::String("Map: ") + ce::chordSetName(i)).toRawUTF8(),
              { {SRC,0}, {STY,0}, {SCL,0}, {WAVE,1} }, i);
        return L;
    }();
    return list;
}

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& s, juce::UndoManager* u) : apvts(s), undo(u) { rescanUser(); }

juce::File PresetManager::getUserFolder() const {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("ChordEngine").getChildFile("Presets");
}
int PresetManager::getNumFactory() const { return (int) factory().size(); }
juce::StringArray PresetManager::getNames() const { return names; }

juce::String PresetManager::getCategory(int i) const {
    return isFactory(i) ? factory()[(size_t) i].category : (i >= 0 && i < names.size() ? juce::String("User") : juce::String());
}
juce::StringArray PresetManager::getCategories() const {
    juce::StringArray c;
    for (int i = 0; i < names.size(); ++i) c.addIfNotAlreadyThere(getCategory(i));
    return c;
}

void PresetManager::rescanUser() {
    names.clear(); userNames.clear();
    for (auto& e : factory()) names.add(e.name);
    auto files = getUserFolder().findChildFiles(juce::File::findFiles, false, "*.xml");
    files.sort();
    for (auto& f : files) { userNames.add(f.getFileNameWithoutExtension()); names.add(f.getFileNameWithoutExtension()); }
    currentIndex = names.indexOf(currentName);
}

void PresetManager::resetAllToDefaults() {
    for (auto* p : apvts.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p))
            if (!isRouting(r->paramID)) r->setValueNotifyingHost(r->getDefaultValue());
}

void PresetManager::applyValues(const std::vector<std::pair<juce::String, float>>& values) {
    for (auto& kv : values)
        if (auto* p = apvts.getParameter(kv.first)) p->setValueNotifyingHost(p->convertTo0to1(kv.second));
}

void PresetManager::setMapData(juce::AudioProcessorValueTreeState& a, juce::UndoManager* u, const juce::String& data) {
    auto c = a.state.getOrCreateChildWithName("ChordMap", u);
    if (c.getProperty("data").toString() != data) c.setProperty("data", data, u);
}

void PresetManager::loadIndex(int index) {
    if (index < 0 || index >= names.size()) return;
    if (undo) undo->beginNewTransaction("Load preset");
    if (isFactory(index)) {
        resetAllToDefaults();
        const auto& e = factory()[(size_t) index];
        applyValues(e.values);
        if (e.mapSet >= 0) {
            const int keyRootPc = (int) apvts.getRawParameterValue(ids::keyRoot)->load();
            const int scale = (int) apvts.getRawParameterValue(ids::scale)->load();
            const auto set = ce::buildChordSet(e.mapSet, 0, keyRootPc, scale);
            ce::ChordMap m;
            for (int k = 0; k < 12; ++k) {
                auto& mc = m.c[(size_t) (60 + k)]; mc.n = set[(size_t) k].n;
                for (int i = 0; i < mc.n; ++i) mc.off[(size_t) i] = (int8_t) set[(size_t) k].off[(size_t) i];
            }
            setMapData(apvts, undo, juce::String(ce::mapToString(m)));
            if (auto* p = apvts.getParameter(ids::mapWrapBase)) p->setValueNotifyingHost(p->convertTo0to1(60.f));
            if (auto* p = apvts.getParameter(ids::mapWrap)) p->setValueNotifyingHost(1.f);
        }
    } else {
        loadUserFile(getUserFolder().getChildFile(names[index] + ".xml"));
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
    auto tree = juce::ValueTree::fromXml(*xml);
    resetAllToDefaults();
    for (int i = 0; i < tree.getNumChildren(); ++i) {
        auto c = tree.getChild(i);
        if (c.hasType("ChordMap")) { setMapData(apvts, undo, c.getProperty("data").toString()); continue; }
        const auto id = c.getProperty("id").toString();
        if (id.isEmpty() || isRouting(id) || !c.hasProperty("value")) continue;
        if (auto* p = apvts.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1((float) (double) c.getProperty("value")));
    }
}

bool PresetManager::saveUser(const juce::String& rawName) {
    auto name = juce::File::createLegalFileName(rawName.trim());
    if (name.isEmpty()) return false;
    auto dir = getUserFolder();
    if (!dir.createDirectory()) return false;
    auto xml = apvts.copyState().createXml();
    if (xml == nullptr) return false;
    xml->setAttribute("presetName", name);
    if (!xml->writeTo(dir.getChildFile(name + ".xml"))) return false;
    currentName = name;
    rescanUser();
    return true;
}

bool PresetManager::deleteUser(const juce::String& name) {
    if (!userNames.contains(name)) return false;
    const bool ok = getUserFolder().getChildFile(name + ".xml").deleteFile();
    rescanUser();
    return ok;
}

void PresetManager::next() { if (!names.isEmpty()) loadIndex(currentIndex < 0 ? 0 : (currentIndex + 1) % names.size()); }
void PresetManager::prev() { if (!names.isEmpty()) loadIndex(currentIndex < 0 ? names.size() - 1 : (currentIndex + names.size() - 1) % names.size()); }

void PresetManager::setCurrentName(const juce::String& n) {
    currentName = n.isEmpty() ? "Init" : n;
    currentIndex = names.indexOf(currentName);
}

void PresetManager::storeSlot(int slot) { if (slot >= 0 && slot <= 1) slots[slot] = apvts.copyState(); }

void PresetManager::recallSlot(int slot) {
    if (slot < 0 || slot > 1) return;
    if (slot == currentSlot && slots[slot].isValid()) return;
    slots[currentSlot] = apvts.copyState();
    currentSlot = slot;
    if (!slots[slot].isValid()) { slots[slot] = apvts.copyState(); return; }
    if (undo) undo->beginNewTransaction("A/B compare");
    apvts.replaceState(slots[slot].createCopy());
}

void PresetManager::writeExtra(juce::XmlElement& parent) const {
    auto* meta = parent.createNewChildElement("CEMeta");
    meta->setAttribute("presetName", currentName);
    meta->setAttribute("currentSlot", currentSlot);
    for (int i = 0; i < 2; ++i)
        if (slots[i].isValid())
            if (auto x = slots[i].createXml()) meta->createNewChildElement(i == 0 ? "SlotA" : "SlotB")->addChildElement(x.release());
}

void PresetManager::readExtra(const juce::XmlElement& constParent) {
    auto& parent = const_cast<juce::XmlElement&>(constParent);
    if (auto* meta = parent.getChildByName("CEMeta")) {
        setCurrentName(meta->getStringAttribute("presetName", "Init"));
        currentSlot = juce::jlimit(0, 1, meta->getIntAttribute("currentSlot", 0));
        for (int i = 0; i < 2; ++i) {
            slots[i] = {};
            if (auto* s = meta->getChildByName(i == 0 ? "SlotA" : "SlotB"))
                if (auto* inner = s->getFirstChildElement()) slots[i] = juce::ValueTree::fromXml(*inner);
        }
        parent.removeChildElement(meta, true);
    }
}
