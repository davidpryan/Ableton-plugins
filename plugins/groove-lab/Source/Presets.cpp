#include "Presets.h"
#include "Params.h"
#include "Engine/GrooveEngine.h"

namespace {
using V = std::vector<std::pair<juce::String, float>>;
juce::String L(int lane, const char* suffix) { return "l" + juce::String(lane) + suffix; }

// Settings that presets never touch (routing, output and per-lane note assignments).
bool isRouting(const juce::String& id) {
    if (id == ids::outChannel || id == ids::midiOut || id == ids::exportBars || id == ids::synthOn || id == ids::synthVol
        || id == ids::kit || id == ids::audition || id == ids::live || id == ids::slot || id == ids::randMode)
        return true;
    return id.startsWith("l") && id.length() > 2 && id.endsWith("Note");
}

// style: 0 2-Step 1 UK Garage 2 Dubstep 3 Speed Garage 4 Grime 5 Broken Beat
// rate: 0 1/8 1/16 1/16T 1/32    grids: 0 1/8 1/16 1/32    ghost pos: 0 1/32 1/16T 1/16 1/8
const char *MODE = ids::mode, *STY = ids::style, *DEN = ids::density, *VAR = ids::variation, *SWG = ids::swing,
    *HSW = ids::hSwing, *MRP = ids::morph, *STP = ids::steps, *SEED = ids::seed, *RATE = ids::rate, 
    *PROB = ids::genProb, *RRL = ids::reroll, *HG = ids::hGrid, *HQ = ids::hQuant, *HS = ids::hSpread,
    *HVS = ids::hVelSpread, *HVG = ids::hVelGroove, *HGH = ids::hGhost, *HGV = ids::hGhostVel, *HGP = ids::hGhostPos,
    *HL = ids::hLatency, *HGEN = ids::humGen;
}

const std::vector<PresetManager::Entry>& PresetManager::factory() {
    static const std::vector<Entry> list = [] {
        std::vector<Entry> A;
        auto P = [&](const char* cat, const char* name, V v) { A.push_back({ name, cat, std::move(v) }); };

        P("Basic", "Init", { {STY,0}, {DEN,0.6f}, {VAR,0.3f}, {SWG,0.15f}, {SEED,7} });

        // ---- 2-Step ----
        P("2-Step", "Classic 2-Step", { {STY,0}, {DEN,0.6f}, {VAR,0.25f}, {SWG,0.2f}, {SEED,11} });
        P("2-Step", "Sparse 2-Step", { {STY,0}, {DEN,0.3f}, {VAR,0.2f}, {SWG,0.25f}, {SEED,4} });
        P("2-Step", "Busy 2-Step", { {STY,0}, {DEN,0.9f}, {VAR,0.45f}, {SWG,0.18f}, {SEED,23} });
        P("2-Step", "Skippy Shuffle", { {STY,0}, {DEN,0.7f}, {VAR,0.5f}, {SWG,0.4f}, {SEED,31}, {PROB,1} });
        P("2-Step", "Two Bar Roller", { {STY,0}, {DEN,0.65f}, {VAR,0.5f}, {SWG,0.22f}, {STP,32}, {SEED,52} });
        P("2-Step", "Sunday Skank", { {STY,0}, {DEN,0.5f}, {VAR,0.35f}, {SWG,0.3f}, {SEED,77}, {HGEN,1}, {HS,5}, {HVS,0.2f} });
        P("2-Step", "Wonky Morph", { {STY,0}, {DEN,0.6f}, {VAR,0.6f}, {SWG,0.2f}, {SEED,63}, {MRP,0.5f} });

        // ---- UK Garage ----
        P("UK Garage", "Vintage UKG", { {STY,1}, {DEN,0.6f}, {VAR,0.3f}, {SWG,0.28f}, {SEED,15} });
        P("UK Garage", "Shuffled Skip", { {STY,1}, {DEN,0.75f}, {VAR,0.45f}, {SWG,0.38f}, {SEED,90}, {PROB,1} });
        P("UK Garage", "Triplet Garage", { {STY,1}, {DEN,0.55f}, {VAR,0.3f}, {RATE,2}, {STP,12}, {SWG,0}, {SEED,8} });
        P("UK Garage", "Dark Garage", { {STY,1}, {DEN,0.4f}, {VAR,0.35f}, {SWG,0.2f}, {SEED,66} });

        // ---- Speed Garage / 4x4 ----
        P("Speed Garage", "Speed Garage 4x4", { {STY,3}, {DEN,0.6f}, {VAR,0.25f}, {SWG,0.12f}, {SEED,3} });
        P("Speed Garage", "Bassline House", { {STY,3}, {DEN,0.85f}, {VAR,0.4f}, {SWG,0.18f}, {SEED,29} });
        P("Speed Garage", "Warehouse Shuffle", { {STY,3}, {DEN,0.7f}, {VAR,0.5f}, {SWG,0.32f}, {SEED,101}, {PROB,1} });

        // ---- Dubstep ----
        P("Dubstep", "Half-Time Heavy", { {STY,2}, {DEN,0.4f}, {VAR,0.25f}, {SWG,0.1f}, {SEED,17} });
        P("Dubstep", "Deep Dub", { {STY,2}, {DEN,0.55f}, {VAR,0.35f}, {SWG,0.15f}, {SEED,42}, {L(5,ids::sLvl),0.9f} });
        P("Dubstep", "Sparse Rim Dub", { {STY,2}, {DEN,0.25f}, {VAR,0.3f}, {SWG,0.08f}, {SEED,13} });
        P("Dubstep", "Rolling Hats Dub", { {STY,2}, {DEN,0.8f}, {VAR,0.5f}, {SWG,0.12f}, {STP,32}, {SEED,58} });

        // ---- Grime ----
        P("Grime", "Eski Grime 140", { {STY,4}, {DEN,0.55f}, {VAR,0.3f}, {SWG,0.05f}, {SEED,9} });
        P("Grime", "Sub Grime", { {STY,4}, {DEN,0.4f}, {VAR,0.25f}, {SWG,0.08f}, {SEED,20} });
        P("Grime", "Rapid Grime", { {STY,4}, {DEN,0.85f}, {VAR,0.55f}, {SWG,0.06f}, {SEED,35}, {RATE,3}, {STP,32} });

        // ---- Broken Beat ----
        P("Broken Beat", "Broken Beat Funk", { {STY,5}, {DEN,0.65f}, {VAR,0.4f}, {SWG,0.2f}, {SEED,19} });
        P("Broken Beat", "Nu Jazz Brush", { {STY,5}, {DEN,0.45f}, {VAR,0.5f}, {SWG,0.28f}, {SEED,81}, {PROB,1} });
        P("Broken Beat", "West London Skip", { {STY,5}, {DEN,0.75f}, {VAR,0.55f}, {SWG,0.25f}, {SEED,47} });

        // ---- Probability / Polymeter ----
        P("Probability", "Stochastic Garage", { {STY,1}, {DEN,0.8f}, {VAR,0.8f}, {SWG,0.25f}, {PROB,1}, {RRL,1}, {SEED,5} });
        P("Probability", "Fixed Dice Loop", { {STY,0}, {DEN,0.7f}, {VAR,0.7f}, {SWG,0.2f}, {PROB,1}, {RRL,0}, {SEED,12} });
        P("Probability", "Hats Follow Kick", { {STY,2}, {DEN,0.4f}, {VAR,0.3f}, {SWG,0.1f}, {SEED,6}, {L(3,ids::sChain),1.f}, {L(3,ids::sChainP),0.6f}, {L(7,ids::sChain),2.f}, {L(7,ids::sChainP),0.5f} });
        P("Probability", "Claps Answer Snare", { {STY,0}, {DEN,0.6f}, {VAR,0.4f}, {SEED,26}, {L(2,ids::sChain),2.f}, {L(2,ids::sChainP),0.7f} });
        P("Polymeter", "3 Against 4", { {STY,0}, {DEN,0.65f}, {VAR,0.3f}, {SEED,14}, {L(3,ids::sLen),12.f}, {L(6,ids::sLen),14.f}, {L(7,ids::sLen),10.f} });
        P("Polymeter", "Drifting Perc", { {STY,4}, {DEN,0.55f}, {VAR,0.4f}, {SEED,38}, {L(5,ids::sLen),15.f}, {L(6,ids::sLen),13.f}, {L(4,ids::sLen),11.f} });

        // ---- Humanizer (Mode = Humanizer: processes incoming MIDI) ----
        P("Humanizer", "Human Light", { {MODE,1}, {HS,6}, {HVS,0.15f}, {HL,15} });
        P("Humanizer", "Drunk Drummer", { {MODE,1}, {HS,22}, {HVS,0.5f}, {HSW,0.1f}, {HL,30} });
        P("Humanizer", "MPC Swing 54%", { {MODE,1}, {HQ,1}, {HSW,0.08f}, {HG,1}, {HS,0}, {HVS,0}, {HL,30} });
        P("Humanizer", "MPC Swing 58%", { {MODE,1}, {HQ,1}, {HSW,0.16f}, {HG,1}, {HS,0}, {HVS,0}, {HL,30} });
        P("Humanizer", "MPC Swing 62%", { {MODE,1}, {HQ,1}, {HSW,0.24f}, {HG,1}, {HS,0}, {HVS,0}, {HL,35} });
        P("Humanizer", "MPC Swing 66%", { {MODE,1}, {HQ,1}, {HSW,0.32f}, {HG,1}, {HS,0}, {HVS,0}, {HL,40} });
        P("Humanizer", "Garage Shuffle", { {MODE,1}, {HQ,0.8f}, {HSW,0.3f}, {HG,1}, {HS,4}, {HVS,0.15f}, {HL,35} });
        P("Humanizer", "Dilla Late", { {MODE,1}, {HQ,0.5f}, {HSW,0.12f}, {HG,1}, {HS,18}, {HVS,0.3f}, {HL,45} });
        P("Humanizer", "Tight Grid", { {MODE,1}, {HQ,1}, {HSW,0}, {HG,1}, {HS,0}, {HVS,0}, {HL,40} });
        P("Humanizer", "Ghost Funk", { {MODE,1}, {HQ,0.3f}, {HS,8}, {HVS,0.25f}, {HVG,0.4f}, {HGH,0.35f}, {HGV,0.35f}, {HGP,2}, {HL,25} });
        P("Humanizer", "Hat Ghosts 1/32", { {MODE,1}, {HS,4}, {HGH,0.5f}, {HGV,0.3f}, {HGP,0}, {HL,20} });
        P("Humanizer", "Accent The Ups", { {MODE,1}, {HVG,-0.7f}, {HS,5}, {HVS,0.1f} });

        // ---- Both (generator + humanizer on incoming MIDI) ----
        P("Both", "Garage + Humanize", { {MODE,2}, {STY,0}, {DEN,0.6f}, {VAR,0.35f}, {SWG,0.2f}, {SEED,11}, {HGEN,1}, {HS,8}, {HVS,0.2f}, {HQ,0.6f}, {HSW,0.2f}, {HG,1} });
        // ---- Beat School (1.1): one preset per genre, with the recommended swing and lane push/pull ----
        // genre: 1 Footwork 2 Amapiano 3 Dembow 4 Dilla Swing 5 Baile Funk 6 Phonk   (tempo hint in the name)
        for (int g = 1; g <= gl::kNumGenres; ++g) {
            const auto& su = gl::genreSetup(g);
            V v { {ids::genre, (float) g}, {DEN, su.density}, {VAR, su.variation}, {SWG, su.swing}, {STP, (float) su.steps},
                  {RATE, 1}, {ids::swingGrid, 1}, {SEED, (float) (20 + g * 7)} };
            for (int l = 0; l < gl::kLanes; ++l) v.push_back({ L(l, ids::sShift), su.shift[(size_t) l] });
            A.push_back({ juce::String(gl::genreName(g)) + " " + juce::String(su.bpm), "Beat School", std::move(v) });
        }
        P("Beat School", "Dilla Morph", { {ids::genre,4}, {DEN,0.55f}, {VAR,0.5f}, {SWG,0.3f}, {RATE,1}, {ids::swingGrid,1}, {SEED,66}, {MRP,0.5f}, {HGEN,1}, {HS,10}, {HVS,0.25f} });
        P("Beat School", "Amapiano Rolling", { {ids::genre,2}, {DEN,0.8f}, {VAR,0.35f}, {SWG,0.16f}, {RATE,1}, {ids::swingGrid,1}, {SEED,41}, {PROB,1} });
        P("Beat School", "Footwork Two Bar", { {ids::genre,1}, {DEN,0.7f}, {VAR,0.5f}, {STP,32}, {RATE,1}, {SEED,58} });
        P("Beat School", "Dembow Sparse", { {ids::genre,3}, {DEN,0.4f}, {VAR,0.1f}, {RATE,1}, {SEED,12} });
        return A;
    }();
    return list;
}

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& s, juce::UndoManager* u) : apvts(s), undo(u) { rescanUser(); }

juce::File PresetManager::getUserFolder() const {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("GrooveLab").getChildFile("Presets");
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
        if (auto* p = apvts.getParameter(kv.first)) p->setValueNotifyingHost(p->convertTo0to1(kv.second));
}

void PresetManager::loadIndex(int index) {
    if (index < 0 || index >= names.size()) return;
    if (undo) undo->beginNewTransaction("Load preset");
    if (isFactory(index)) {
        resetAllToDefaults();
        applyValues(factory()[(size_t) index].values);
        if (onFactoryLoaded) onFactoryLoaded();
    } else {
        loadUserFile(getUserFolder().getChildFile(names[index] + ".xml"));
    }
    currentName = names[index];
    currentIndex = index;
    if (onAnyLoaded) onAnyLoaded();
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
    if (tree.hasProperty(ids::bankProp)) apvts.state.setProperty(ids::bankProp, tree.getProperty(ids::bankProp), undo);
}

bool PresetManager::saveUser(const juce::String& rawName) {
    auto name = juce::File::createLegalFileName(rawName.trim());
    if (name.isEmpty()) return false;
    auto dir = getUserFolder();
    if (!dir.createDirectory()) return false;
    auto xml = apvts.copyState().createXml();   // includes the pattern bank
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
    if (slot == currentSlot && slots[slot].isValid()) return;
    slots[currentSlot] = apvts.copyState();
    currentSlot = slot;
    if (!slots[slot].isValid()) { slots[slot] = apvts.copyState(); return; }
    if (undo) undo->beginNewTransaction("A/B compare");
    apvts.replaceState(slots[slot].createCopy());
    if (onAnyLoaded) onAnyLoaded();
}

void PresetManager::writeExtra(juce::XmlElement& parent) const {
    auto* meta = parent.createNewChildElement("GLMeta");
    meta->setAttribute("presetName", currentName);
    meta->setAttribute("currentSlot", currentSlot);
    for (int i = 0; i < 2; ++i)
        if (slots[i].isValid())
            if (auto x = slots[i].createXml()) meta->createNewChildElement(i == 0 ? "SlotA" : "SlotB")->addChildElement(x.release());
}

void PresetManager::readExtra(const juce::XmlElement& constParent) {
    auto& parent = const_cast<juce::XmlElement&>(constParent);
    if (auto* meta = parent.getChildByName("GLMeta")) {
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
