#include "Presets.h"
#include "Params.h"
#include "Engine/Genres.h"

namespace {
using V = std::vector<std::pair<juce::String, float>>;

// Custom grid helper. '.' off, 'X' full, 'x' 0.75, 'g' ghost 0.4, '2'..'6' = ratchet burst.
V grid(const char* pat) {
    V v;
    v.push_back({ ids::pattern, 8.f });
    for (int i = 0; i < 16 && pat[i]; ++i) {
        const char c = pat[i];
        const auto n = juce::String(i);
        float vel = 1.f; int rat = 1; bool on = true;
        switch (c) {
            case '.': on = false; break;
            case 'X': vel = 1.f; break;
            case 'x': vel = 0.75f; break;
            case 'g': vel = 0.4f; break;
            default: if (c >= '2' && c <= '6') { rat = c - '0'; vel = 0.85f; } else on = false; break;
        }
        v.push_back({ "gOn" + n, on ? 1.f : 0.f });
        v.push_back({ "gVel" + n, vel });
        v.push_back({ "gRat" + n, (float) rat });
    }
    return v;
}
V operator+(V a, const V& b) { a.insert(a.end(), b.begin(), b.end()); return a; }

// Values for a beat-school genre at a lesson step: Custom pattern with the lesson's grid and the genre's feel.
V genreValues(int genre, int step) {
    const auto& gi = hat::genreInfo(genre);
    V v = grid(hat::lessonGrid(genre, step).c_str());
    v.push_back({ ids::rate, (float) gi.rate });
    v.push_back({ ids::feel, (float) gi.feel });
    v.push_back({ ids::cycle, 2.f });          // 4 beats = one bar
    v.push_back({ ids::swing, gi.swing });
    v.push_back({ ids::accent, gi.accent });
    v.push_back({ ids::gate, gi.gate });
    v.push_back({ ids::humVel, gi.humanizeVel });
    v.push_back({ ids::humTime, gi.humanizeTime });
    return v;
}

// Routing / output params that presets never touch.
bool isRouting(const juce::String& id) {
    return id == ids::outChannel || id == ids::midiOut || id == ids::triggerMode || id == ids::synthOn
        || id == ids::synthVol || id == ids::exportBars || id == ids::baseNote;
}

// pattern: 0 Straight 1 Trap 2 Accel 3 Decel 4 Stutter 5 Ratchet 6 Skip 7 Triplet 8 Custom
// rate: 0 1/4 1 1/8 2 1/16 3 1/32 4 1/64     feel: 0 straight 1 triplet 2 dotted
// cycle: 0 1b 1 2b 2 4b 3 8b 4 16b           synthType: 0 Closed 1 Open 2 Shaker 3 Click
const char *PAT = ids::pattern, *RATE = ids::rate, *FEEL = ids::feel, *CYC = ids::cycle, *RAT = ids::ratchet,
    *SWG = ids::swing, *GATE = ids::gate, *GRMP = ids::gateRamp, *VS = ids::velStart, *VE = ids::velEnd,
    *VC = ids::velCurve, *ACC = ids::accent, *HV = ids::humVel, *HT = ids::humTime, *PS = ids::pitchStart,
    *PE = ids::pitchEnd, *PC = ids::pitchCurve, *PRB = ids::prob, *DEN = ids::density, *SEED = ids::seed,
    *STYPE = ids::synthType, *STONE = ids::synthTone, *SDEC = ids::synthDecay;
}

const std::vector<PresetManager::Entry>& PresetManager::factory() {
    static const std::vector<Entry> list = [] {
        std::vector<Entry> L;
        auto P = [&](const char* cat, const char* name, V v) { L.push_back({ name, cat, std::move(v) }); };

        P("Basic", "Init 1/16", { {PAT,0}, {RATE,2}, {VS,100}, {VE,100}, {GATE,0.5f}, {CYC,2} });

        // ---- Trap ----
        P("Trap", "Trap Roll Classic", { {PAT,1}, {RATE,2}, {CYC,2}, {VS,95}, {VE,118}, {ACC,0.3f}, {GATE,0.45f} });
        P("Trap", "Trap Roll 2 Bars", { {PAT,1}, {RATE,2}, {CYC,3}, {VS,82}, {VE,122}, {VC,0.4f}, {ACC,0.25f}, {GATE,0.4f} });
        P("Trap", "Atlanta Bounce", { {PAT,6}, {RATE,2}, {CYC,2}, {GATE,0.4f}, {ACC,0.5f}, {SWG,0.1f}, {VS,100}, {VE,100}, {HV,0.15f} });
        P("Trap", "Triplet Flow", { {PAT,7}, {RATE,2}, {FEEL,1}, {CYC,2}, {VS,105}, {VE,105}, {ACC,0.5f}, {GATE,0.5f} });
        P("Trap", "Migos Triplets", { {PAT,0}, {RATE,1}, {FEEL,1}, {CYC,2}, {VS,92}, {VE,112}, {ACC,0.4f}, {GATE,0.55f}, {HV,0.1f} });
        P("Trap", "Rolling 32nds", { {PAT,0}, {RATE,3}, {CYC,1}, {GATE,0.35f}, {VS,70}, {VE,112}, {VC,0.5f} });
        P("Trap", "Build Up Riser", { {PAT,2}, {RATE,2}, {CYC,4}, {VS,50}, {VE,127}, {VC,0.5f}, {PS,-6}, {PE,6}, {GATE,0.4f} });
        P("Trap", "Trap Release", { {PAT,3}, {RATE,2}, {CYC,3}, {VS,122}, {VE,60}, {VC,-0.3f}, {GATE,0.45f} });
        P("Trap", "Stutter Step", { {PAT,4}, {RATE,2}, {CYC,1}, {GATE,0.35f}, {VS,100}, {VE,100}, {ACC,0.4f} });
        P("Trap", "Ghost Hats", { {PAT,0}, {RATE,2}, {CYC,2}, {VS,68}, {VE,68}, {ACC,0.6f}, {HV,0.35f}, {HT,0.15f}, {PRB,0.9f}, {GATE,0.4f} });

        // ---- Drill ----
        P("Drill", "UK Drill Skip", { {PAT,6}, {RATE,2}, {CYC,1}, {GATE,0.3f}, {ACC,0.6f}, {VS,95}, {VE,95} });
        P("Drill", "Drill Slide", grid("X..xX.x.X..xX.xx") + V{ {RATE,2}, {CYC,2}, {GATE,0.3f}, {VS,100}, {VE,100} });
        P("Drill", "Drill Pitch Slide", V{ {PAT,6}, {RATE,2}, {CYC,2}, {GATE,0.3f}, {ACC,0.5f}, {PS,0}, {PE,-5}, {PC,0.4f} });
        P("Drill", "NY Drill Burst", grid("X.x.X.x.X.x.X.4g") + V{ {RATE,2}, {CYC,2}, {GATE,0.35f}, {ACC,0.4f} });
        P("Drill", "Dark Drill Gate", { {PAT,0}, {RATE,2}, {CYC,2}, {GATE,0.2f}, {PRB,0.85f}, {ACC,0.7f}, {DEN,0.85f}, {STONE,0.35f}, {SEED,17} });

        // ---- Rage ----
        P("Rage", "Rage Machine Gun", { {PAT,0}, {RATE,3}, {CYC,1}, {GATE,0.5f}, {VS,110}, {VE,127}, {ACC,0.2f} });
        P("Rage", "Rage Ratchet", { {PAT,5}, {RATE,1}, {RAT,4}, {CYC,2}, {VS,100}, {VE,127}, {GATE,0.5f} });
        P("Rage", "Rage Triplet Mayhem", { {PAT,7}, {RATE,3}, {FEEL,1}, {CYC,2}, {VS,105}, {VE,127}, {ACC,0.3f} });
        P("Rage", "Plugg Bounce", { {PAT,6}, {RATE,2}, {CYC,2}, {SWG,0.25f}, {GATE,0.55f}, {VS,80}, {VE,100}, {HV,0.2f} });
        P("Rage", "Rage Build", { {PAT,2}, {RATE,2}, {CYC,3}, {VS,70}, {VE,127}, {VC,0.4f}, {GATE,0.4f}, {ACC,0.3f} });

        // ---- Lo-fi ----
        P("Lo-Fi", "Lo-Fi Dust", { {PAT,0}, {RATE,1}, {CYC,2}, {GATE,0.6f}, {VS,60}, {VE,60}, {HV,0.5f}, {HT,0.5f}, {PRB,0.85f}, {SWG,0.45f}, {STONE,0.25f}, {SDEC,0.5f} });
        P("Lo-Fi", "Lazy Swing", { {PAT,0}, {RATE,2}, {CYC,2}, {SWG,0.6f}, {VS,55}, {VE,75}, {ACC,0.3f}, {HV,0.4f}, {HT,0.35f}, {STONE,0.35f} });
        P("Lo-Fi", "Boom Bap Pocket", grid("X.g.x.g.X.g.x.gg") + V{ {RATE,2}, {CYC,2}, {SWG,0.3f}, {GATE,0.5f}, {HV,0.3f}, {HT,0.2f}, {STONE,0.35f} });
        P("Lo-Fi", "Tape Shaker", { {PAT,0}, {RATE,2}, {CYC,2}, {STYPE,2}, {VS,50}, {VE,50}, {SWG,0.5f}, {HV,0.5f}, {HT,0.3f}, {ACC,0.4f}, {SDEC,0.5f} });
        P("Lo-Fi", "Jazzy Brush", { {PAT,7}, {RATE,1}, {FEEL,1}, {CYC,2}, {STYPE,2}, {SWG,0.3f}, {VS,45}, {VE,70}, {HV,0.6f}, {HT,0.4f} });

        // ---- Airy ----
        P("Airy", "Purity Air", grid("x..g..x.g..x..g.") + V{ {RATE,2}, {CYC,2}, {STYPE,1}, {SDEC,0.6f}, {STONE,0.8f}, {GATE,1.5f}, {HV,0.3f}, {PRB,0.8f}, {PS,3}, {PE,3} });
        P("Airy", "Glass Shimmer", { {PAT,0}, {RATE,2}, {CYC,2}, {VS,35}, {VE,70}, {VC,0.4f}, {STONE,0.9f}, {SDEC,0.7f}, {DEN,0.7f}, {PRB,0.75f}, {GATE,0.3f}, {SEED,5} });
        P("Airy", "Cloud Roll", { {PAT,1}, {RATE,2}, {CYC,2}, {SWG,0.15f}, {VS,40}, {VE,90}, {STONE,0.85f}, {SDEC,0.6f}, {PRB,0.85f}, {HV,0.25f} });
        P("Airy", "Whisper Ratchet", { {PAT,5}, {RATE,1}, {RAT,3}, {CYC,2}, {STYPE,2}, {VS,30}, {VE,60}, {STONE,0.9f}, {SDEC,0.5f} });
        P("Airy", "Float Triplets", { {PAT,7}, {RATE,2}, {FEEL,1}, {CYC,2}, {GATE,1.0f}, {VS,45}, {VE,45}, {ACC,0.4f}, {STYPE,1}, {SDEC,0.45f}, {STONE,0.7f} });
        P("Airy", "Sparkle Click", grid("x.x.g.x.x.g.xg..") + V{ {RATE,2}, {CYC,2}, {STYPE,3}, {SDEC,0.5f}, {STONE,0.85f}, {HV,0.3f} });

        // ---- House / Techno ----
        P("Club", "Offbeat Open Hat", grid("..X...X...X...X.") + V{ {RATE,2}, {CYC,2}, {STYPE,1}, {GATE,1.5f}, {SDEC,0.45f} });
        P("Club", "House 16ths", { {PAT,0}, {RATE,2}, {CYC,2}, {ACC,0.7f}, {VS,75}, {VE,100}, {SWG,0.2f}, {GATE,0.4f} });
        P("Club", "Techno Drive", { {PAT,0}, {RATE,2}, {CYC,2}, {VS,90}, {VE,90}, {ACC,0.5f}, {GATE,0.3f}, {STONE,0.7f} });
        P("Club", "Garage Skip", { {PAT,6}, {RATE,2}, {CYC,2}, {SWG,0.3f}, {ACC,0.4f}, {VS,90}, {VE,90} });
        P("Club", "DnB Shuffle", grid("X.xxX.x.X.xxX.xx") + V{ {RATE,2}, {CYC,2}, {GATE,0.35f}, {SWG,0.1f} });

        // ---- World / Other ----
        P("Other", "Dembow Hat", grid("X.xxX.x.X.xxX.x.") + V{ {RATE,2}, {CYC,2}, {GATE,0.4f}, {HV,0.15f} });
        P("Other", "Afro Shaker", { {PAT,0}, {RATE,2}, {CYC,2}, {STYPE,2}, {ACC,0.5f}, {SWG,0.2f}, {VS,70}, {VE,70}, {HV,0.2f} });
        P("Other", "Halftime Crawl", { {PAT,0}, {RATE,1}, {CYC,1}, {GATE,0.8f}, {VS,80}, {VE,80}, {ACC,0.3f} });
        P("Other", "Quarter Pulse", { {PAT,0}, {RATE,0}, {CYC,2}, {GATE,0.25f}, {VS,95}, {VE,95} });
        P("Other", "Push-Pull Accel", { {PAT,2}, {RATE,2}, {CYC,1}, {VS,80}, {VE,120}, {GATE,0.4f} });
        P("Other", "Dotted Delay Feel", { {PAT,0}, {RATE,2}, {FEEL,2}, {CYC,3}, {GATE,0.6f}, {VS,90}, {VE,90}, {ACC,0.3f} });
        P("Other", "Random Scatter", grid("XXXXXXXXXXXXXXXX") + V{ {RATE,2}, {CYC,2}, {PRB,0.6f}, {HV,0.4f}, {SEED,7} });
        P("Other", "Probability Rain", { {PAT,0}, {RATE,3}, {CYC,2}, {PRB,0.5f}, {VS,50}, {VE,90}, {DEN,0.8f}, {SEED,11}, {GATE,0.4f} });
        P("Other", "Pitch Dive", { {PAT,0}, {RATE,2}, {CYC,1}, {PS,12}, {PE,-12}, {PC,0.3f}, {GATE,0.4f} });
        P("Other", "Pitch Climb Trap", { {PAT,1}, {RATE,2}, {CYC,2}, {PS,-8}, {PE,8}, {VS,90}, {VE,120} });
        P("Other", "Fade Out Roll", { {PAT,0}, {RATE,3}, {CYC,1}, {DEN,0.5f}, {VS,120}, {VE,30}, {GATE,0.4f} });
        P("Other", "Gate Chop", { {PAT,0}, {RATE,2}, {CYC,2}, {GRMP,0.8f}, {GATE,0.25f}, {ACC,0.3f} });

        // ---- Beat School (1.1): each genre's finished hat groove; use the School panel for the lessons ----
        for (int g = 0; g < hat::kNumGenres; ++g)
            P("Beat School", (juce::String(hat::genreInfo(g).name) + " " + juce::String(hat::genreInfo(g).bpm)).toRawUTF8(),
              genreValues(g, hat::kNumLessons - 1));
        P("Beat School", "Footwork Skitter", grid("X.xgX.xgXgxgX.3g") + V{ {RATE,2}, {CYC,2}, {GATE,0.35f}, {HV,0.2f}, {HT,0.05f} });
        P("Beat School", "Amapiano Bounce", grid("XgxgXgXgXgxgXgXg") + V{ {RATE,2}, {CYC,2}, {SWG,0.16f}, {GATE,0.35f}, {HT,0.12f}, {ACC,0.4f} });
        P("Beat School", "Dilla Drift", grid("XgxgXgxgXg.gxgxg") + V{ {RATE,2}, {CYC,2}, {SWG,0.36f}, {HV,0.4f}, {HT,0.4f}, {GATE,0.5f} });
        P("Beat School", "Phonk Triple Roll", grid("X.x.X.x.X.x.X333") + V{ {RATE,2}, {CYC,2}, {SWG,0.06f}, {GATE,0.4f}, {ACC,0.35f} });
        return L;
    }();
    return list;
}

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& s, juce::UndoManager* u) : apvts(s), undo(u) {
    rescanUser();
}

juce::File PresetManager::getUserFolder() const {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("HatRoller").getChildFile("Presets");
}

int PresetManager::getNumFactory() const { return (int) factory().size(); }
juce::StringArray PresetManager::getNames() const { return names; }

juce::String PresetManager::getCategory(int i) const {
    return isFactory(i) ? factory()[(size_t) i].category : (i >= 0 && i < names.size() ? juce::String("User") : juce::String());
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
        if (auto* p = apvts.getParameter(kv.first))
            p->setValueNotifyingHost(p->convertTo0to1(kv.second));
}

void PresetManager::applyLessonStep(int genre, int step) {
    genre = juce::jlimit(0, hat::kNumGenres - 1, genre);
    step = juce::jlimit(0, hat::kNumLessons - 1, step);
    if (undo) undo->beginNewTransaction("Lesson");
    resetAllToDefaults();
    applyValues(genreValues(genre, step));
    currentName = juce::String(hat::genreInfo(genre).name) + " lesson " + juce::String(step + 1);
    currentIndex = names.indexOf(currentName);
}

void PresetManager::loadIndex(int index) {
    if (index < 0 || index >= names.size()) return;
    if (undo) undo->beginNewTransaction("Load preset");
    if (isFactory(index)) {
        resetAllToDefaults();
        applyValues(factory()[(size_t) index].values);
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
}

void PresetManager::recallSlot(int slot) {
    if (slot < 0 || slot > 1) return;
    if (slot == currentSlot && slots[slot].isValid()) { return; }
    slots[currentSlot] = apvts.copyState();          // keep edits made in the slot we are leaving
    currentSlot = slot;
    if (!slots[slot].isValid()) { slots[slot] = apvts.copyState(); return; } // empty: becomes a copy of current
    if (undo) undo->beginNewTransaction("A/B compare");
    apvts.replaceState(slots[slot].createCopy());
}

void PresetManager::writeExtra(juce::XmlElement& parent) const {
    auto* meta = parent.createNewChildElement("HRMeta");
    meta->setAttribute("presetName", currentName);
    meta->setAttribute("currentSlot", currentSlot);
    for (int i = 0; i < 2; ++i)
        if (slots[i].isValid())
            if (auto x = slots[i].createXml()) meta->createNewChildElement(i == 0 ? "SlotA" : "SlotB")->addChildElement(x.release());
}

void PresetManager::readExtra(const juce::XmlElement& constParent) {
    auto& parent = const_cast<juce::XmlElement&>(constParent);
    if (auto* meta = parent.getChildByName("HRMeta")) {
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
