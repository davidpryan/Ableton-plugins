#include "Presets.h"
#include "Params.h"
#include "Engine/SubEngine.h"

namespace {
using V = std::vector<std::pair<juce::String, float>>;

// Settings that presets never touch (routing and host-dependent items).
bool isRouting(const juce::String& id) {
    return id == ids::duckMidiCh || id == ids::duckMidiNote || id == ids::duckPreview || id == ids::seqPreview || id == ids::bendRange;
}

// step switches ds0..ds15 from a bit mask
V steps(unsigned mask, V v = {}) {
    for (int i = 0; i < 16; ++i) v.push_back({ juce::String(ids::stepPrefix) + juce::String(i), (mask >> i) & 1u ? 1.f : 0.f });
    return v;
}
// Glide sequencer pattern from text: one token per step, '.' = rest, a number = semitones from the root,
// '>' prefix = slide in from the previous note, '^' prefix = accent. Unlisted steps rest.
V seqPat(const char* text, int grid, int len = 16, float slideMs = 180.f, float gate = 0.6f) {
    V v { { ids::seqOn, 1.f }, { ids::seqGrid, (float) grid }, { ids::seqSteps, (float) len },
          { ids::seqSlide, slideMs }, { ids::seqGate, gate } };
    const auto toks = juce::StringArray::fromTokens(text, " ", "");
    for (int i = 0; i < 16; ++i) {
        juce::String t = i < toks.size() ? toks[i] : juce::String(".");
        const bool rest = t == ".";
        const bool slide = t.contains(">"), acc = t.contains("^");
        t = t.removeCharacters(">^");
        v.push_back({ juce::String(ids::seqOnPrefix) + juce::String(i), rest ? 0.f : 1.f });
        v.push_back({ juce::String(ids::seqNotePrefix) + juce::String(i), rest ? 0.f : (float) t.getIntValue() });
        v.push_back({ juce::String(ids::seqSlidePrefix) + juce::String(i), slide ? 1.f : 0.f });
        v.push_back({ juce::String(ids::seqAccPrefix) + juce::String(i), acc ? 1.f : 0.f });
    }
    return v;
}
V operator+(V a, const V& b) { a.insert(a.end(), b.begin(), b.end()); return a; }

const char *WAVE = ids::wave, *PUNCH = ids::pitchAmt, *PT = ids::pitchTime, *PC = ids::pitchCurve, *DEC = ids::decay,
    *ATK = ids::attack, *SUS = ids::sustain, *REL = ids::release, *GLD = ids::glide, *GM = ids::glideMode,
    *LEG = ids::legatoEnv, *CLK = ids::click, *CTN = ids::clickTone, *HRM = ids::harm, *DT = ids::driveType,
    *DRV = ids::drive, *DMX = ids::driveMix, *TONE = ids::tone, *HPF = ids::hpf, *LVL = ids::level,
    *TRN = ids::transpose, *DTRIG = ids::duckTrig, *DDEP = ids::duckDepth, *DGRID = ids::duckGrid,
    *DSTEPS = ids::duckSteps, *DLEN = ids::duckLen, *DATK = ids::duckAttack, *DSHAPE = ids::duckShape,
    *DCH = ids::duckMidiCh, *DNOTE = ids::duckMidiNote;
// grid: 0 1/16  1 1/8  2 1/4  3 1/2  4 1 bar      shape: 0 Pump 1 Linear 2 Pluck 3 Swell 4 Gate 5 S-Curve
// wave: 0 Sine 1 Triangle 2 Saw 3 Square 4 Warm   drive: 0 Soft 1 Tube 2 Fold 3 Hard   glide mode: 0 Off 1 Legato 2 Always
// trigger: 0 Off 1 Host Beat 2 MIDI
const V HELD = { {PUNCH,0}, {DEC,4000}, {SUS,1}, {ATK,6}, {REL,160} };   // sustained sub: no punch, holds while the key is down
}

const std::vector<PresetManager::Entry>& PresetManager::factory() {
    static const std::vector<Entry> list = [] {
        std::vector<Entry> A;
        auto P = [&](const char* cat, const char* name, V v) { A.push_back({ name, cat, std::move(v) }); };

        P("Basic", "Init", {});

        // ---- 808 ----
        P("808", "808 Classic", { {PUNCH,14}, {PT,55}, {DEC,1400}, {HRM,0.15f}, {CLK,0.1f} });
        P("808", "808 Long Boom", { {PUNCH,10}, {PT,80}, {DEC,3000}, {REL,400}, {HRM,0.2f} });
        P("808", "808 Short Punch", { {PUNCH,20}, {PT,40}, {PC,0.7f}, {DEC,380}, {REL,60}, {CLK,0.25f} });
        P("808", "808 Tight Trap", { {PUNCH,16}, {PT,35}, {DEC,650}, {DRV,0.15f}, {HRM,0.25f}, {TONE,5000}, {CLK,0.15f} });
        P("808", "808 Booming Low", { {PUNCH,8}, {PT,70}, {DEC,2400}, {TONE,1800}, {HRM,0.1f}, {LVL,-4} });
        P("808", "808 Clicky", { {PUNCH,18}, {PT,30}, {DEC,700}, {CLK,0.6f}, {CTN,0.7f}, {HRM,0.2f} });
        P("808", "808 Warm Tape", { {WAVE,4}, {PUNCH,12}, {PT,60}, {DEC,1300}, {DT,1}, {DRV,0.22f}, {TONE,3500}, {HRM,0.25f} });

        // ---- Dirty ----
        P("Dirty", "808 Dirty", { {PUNCH,14}, {DEC,1100}, {DT,1}, {DRV,0.45f}, {HRM,0.3f}, {TONE,4500} });
        P("Dirty", "808 Fold", { {PUNCH,14}, {DEC,900}, {DT,2}, {DRV,0.5f}, {DMX,0.7f}, {TONE,3500} });
        P("Dirty", "808 Hard Clip", { {PUNCH,16}, {DEC,800}, {DT,3}, {DRV,0.35f}, {TONE,5000} });
        P("Dirty", "Crushed Sub", { {PUNCH,12}, {DEC,1000}, {DT,3}, {DRV,0.7f}, {DMX,0.55f}, {TONE,2800}, {LVL,-6} });
        P("Dirty", "Gritty Distant", { {WAVE,4}, {PUNCH,10}, {DEC,1500}, {DT,1}, {DRV,0.6f}, {TONE,1800}, {HRM,0.4f} });

        // ---- Slides ----
        P("Slide", "808 Glide", { {PUNCH,10}, {DEC,2500}, {GLD,140}, {GM,1}, {LEG,1}, {HRM,0.2f} });
        P("Slide", "808 Smooth Slide", { {PUNCH,8}, {PT,70}, {DEC,3200}, {GLD,260}, {GM,1}, {LEG,1}, {HRM,0.2f} });
        P("Slide", "Always Glide", { {PUNCH,8}, {DEC,2200}, {GLD,180}, {GM,2}, {LEG,0}, {HRM,0.15f} });
        P("Slide", "Quick Slide", { {PUNCH,12}, {DEC,1800}, {GLD,70}, {GM,1}, {LEG,1} });

        // ---- Sub ----
        P("Sub", "Pure Sub", HELD + V { {TONE,1200}, {ATK,8} });
        P("Sub", "Deep Triangle", HELD + V { {WAVE,1}, {TONE,900}, {HRM,0.1f}, {ATK,6}, {REL,200} });
        P("Sub", "Warm Sub", HELD + V { {WAVE,4}, {PUNCH,2}, {PT,30}, {HRM,0.25f}, {DRV,0.12f}, {SUS,0.9f}, {TONE,3500} });
        P("Sub", "Sub Plus Harmonics", HELD + V { {HRM,0.6f}, {TONE,6000} });
        P("Sub", "Round Mono Bass", V { {WAVE,1}, {PUNCH,3}, {PT,40}, {DEC,1500}, {SUS,0.8f}, {REL,120}, {HRM,0.3f}, {DRV,0.2f}, {TONE,2500} });
        P("Sub", "Saw Bass Low", V { {WAVE,2}, {PUNCH,0}, {DEC,2000}, {SUS,0.8f}, {TONE,900}, {DRV,0.2f} });
        P("Sub", "Square Sub", HELD + V { {WAVE,3}, {TONE,500} });
        P("Sub", "Small Speaker Translate", HELD + V { {HRM,0.75f}, {TONE,7000}, {DRV,0.2f}, {DT,1} });
        P("Sub", "Dark Rumble", HELD + V { {TONE,400}, {ATK,40}, {REL,600}, {HPF,28} });

        // ---- Kicks / tones ----
        P("Kick", "Sub Kick Short", V { {PUNCH,30}, {PT,25}, {PC,0.9f}, {DEC,250}, {REL,40}, {CLK,0.5f}, {TONE,6000}, {DRV,0.1f} });
        P("Kick", "Boom Kick", V { {PUNCH,24}, {PT,45}, {PC,0.8f}, {DEC,700}, {REL,80}, {CLK,0.35f} });
        P("Kick", "Laser Tom", V { {PUNCH,36}, {PT,90}, {PC,0.3f}, {DEC,500}, {TRN,12} });

        // ---- Swell ----
        P("Swell", "Slow Swell Sub", HELD + V { {WAVE,4}, {ATK,450}, {REL,800}, {TONE,1500}, {HRM,0.2f} });
        P("Swell", "Rising Drop", V { {WAVE,0}, {PUNCH,12}, {PT,500}, {PC,0}, {ATK,500}, {DEC,4000}, {SUS,1}, {REL,1200}, {TONE,2500} });
        P("Swell", "Breathing Sub", steps(0x1, HELD + V { {WAVE,4}, {ATK,30}, {DTRIG,1}, {DDEP,0.9f}, {DGRID,4}, {DSTEPS,1}, {DLEN,1}, {DSHAPE,5}, {HRM,0.2f} }));
        P("Swell", "Two-Beat Swell", steps(0x1, HELD + V { {DTRIG,1}, {DDEP,1}, {DGRID,3}, {DSTEPS,2}, {DLEN,1}, {DSHAPE,3}, {ATK,4} }));

        // ---- Ducking (host beat) ----
        P("Duck", "Pump 4/4", steps(0xF, HELD + V { {DTRIG,1}, {DDEP,0.85f}, {DGRID,2}, {DSTEPS,4}, {DLEN,0.9f}, {DSHAPE,0} }));
        P("Duck", "Pump Offbeat", steps(0xAA, HELD + V { {DTRIG,1}, {DDEP,0.8f}, {DGRID,1}, {DSTEPS,8}, {DLEN,1.0f}, {DSHAPE,0} }));
        P("Duck", "Half-time Duck", steps(0x5, HELD + V { {DTRIG,1}, {DDEP,0.85f}, {DGRID,2}, {DSTEPS,4}, {DLEN,1.2f}, {DSHAPE,0} }));
        P("Duck", "Gate Chop 1/8", steps(0xFF, HELD + V { {DTRIG,1}, {DDEP,1.0f}, {DGRID,1}, {DSTEPS,8}, {DLEN,1.0f}, {DSHAPE,4}, {DATK,0.5f} }));
        P("Duck", "Sixteenth Flutter", steps(0xFFFF, HELD + V { {DTRIG,1}, {DDEP,0.6f}, {DGRID,0}, {DSTEPS,16}, {DLEN,1.0f}, {DSHAPE,2} }));
        P("Duck", "Long Breath", steps(0x1, HELD + V { {DTRIG,1}, {DDEP,0.9f}, {DGRID,4}, {DSTEPS,1}, {DLEN,1.0f}, {DSHAPE,5} }));
        P("Duck", "Syncopated Pump", steps(0x0149, HELD + V { {DTRIG,1}, {DDEP,0.85f}, {DGRID,0}, {DSTEPS,16}, {DLEN,3.0f}, {DSHAPE,0} }));
        P("Duck", "808 Under the Kick", steps(0x1, V { {PUNCH,12}, {DEC,1600}, {HRM,0.2f}, {DTRIG,1}, {DDEP,0.7f}, {DGRID,2}, {DSTEPS,4}, {DLEN,0.5f}, {DSHAPE,2} }));

        // ---- Ducking (MIDI trigger): send the kick MIDI into this track on the trigger channel ----
        P("Duck", "MIDI Kick Sidechain", HELD + V { {DTRIG,2}, {DDEP,0.9f}, {DGRID,2}, {DLEN,1.0f}, {DSHAPE,0}, {DCH,10}, {DNOTE,-1} });
        P("Duck", "MIDI Tight Duck", HELD + V { {DTRIG,2}, {DDEP,0.8f}, {DGRID,2}, {DLEN,0.5f}, {DSHAPE,2}, {DCH,10}, {DNOTE,-1} });
        P("Duck", "808 MIDI Duck", V { {PUNCH,12}, {DEC,1600}, {HRM,0.2f}, {DTRIG,2}, {DDEP,0.7f}, {DGRID,2}, {DLEN,0.5f}, {DSHAPE,2}, {DCH,10}, {DNOTE,-1} });

        // ---- Drill: the 808 glide sequencer (hold a key = the root; grid 0 1/32  1 1/16  2 1/8  3 1/16T  4 1/8T) ----
        const V D808 = { {PUNCH,10}, {PT,50}, {DEC,1800}, {REL,220}, {HRM,0.25f}, {DT,1}, {DRV,0.2f}, {TONE,3500}, {CLK,0.1f}, {PC,0.4f} };
        P("Drill", "Drill Slide Classic", D808 + seqPat("^0 . . 0 . . >12 . ^0 . . >-5 . . 0 .", 1));
        P("Drill", "UK Drill Bounce", D808 + seqPat("^0 . 0 . . >7 . . ^0 . . 0 . >5 . .", 1, 16, 220.f));
        P("Drill", "Long Slide Octave", D808 + seqPat("^0 . . . . . >12 . . . . . ^0 . >-12 .", 1, 16, 320.f, 0.9f));
        P("Drill", "Chicago Drill Triplet", D808 + seqPat("^0 . 0 0 . 0 ^3 . 3 . 0 0 . . >-2 .", 3, 12, 140.f));
        P("Drill", "Minor Crawl", D808 + seqPat("^0 . . >3 . . >5 . ^0 . . >-2 . . >-5 .", 2, 16, 260.f, 0.95f));
        P("Drill", "Brooklyn Double Slide", D808 + seqPat("^0 . >7 >12 . . 0 . ^0 . >5 >3 . . 0 .", 1, 16, 170.f));
        P("Drill", "Fast Skitter 1/32", D808 + seqPat("^0 0 . 0 >12 . . . ^0 . 0 0 >7 . >0 .", 0, 16, 90.f, 0.5f));
        P("Drill", "Dark Octave Dive", D808 + seqPat("^0 . . . ^-12 . . . ^0 . . >12 . . >0 .", 2, 8, 240.f, 0.9f) + V { {WAVE,4}, {DRV,0.3f} });
        P("Drill", "Distorted Glide Bass", V { {PUNCH,6}, {PT,40}, {DEC,2200}, {REL,200}, {DT,2}, {DRV,0.45f}, {HRM,0.35f}, {TONE,3000}, {WAVE,4} }
                                             + seqPat("^0 . . 0 . . >7 . ^0 . . . >5 . >0 .", 1, 16, 200.f));
        P("Drill", "Sparse Slide Loop", D808 + seqPat("^0 . . . . . . . . . . . >-5 . . .", 1, 16, 400.f, 0.95f));
        P("Drill", "Sub Walk", HELD + V { {ATK,3} } + seqPat("^0 . . >3 . . . . ^5 . . >3 . . >0 .", 2, 16, 150.f, 0.9f));
        return A;
    }();
    return list;
}

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& s, juce::UndoManager* u) : apvts(s), undo(u) { rescanUser(); }

juce::File PresetManager::getUserFolder() const {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("SubSwell").getChildFile("Presets");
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
    if (tree.hasProperty(ids::curveProp)) apvts.state.setProperty(ids::curveProp, tree.getProperty(ids::curveProp), undo);
}

bool PresetManager::saveUser(const juce::String& rawName) {
    auto name = juce::File::createLegalFileName(rawName.trim());
    if (name.isEmpty()) return false;
    auto dir = getUserFolder();
    if (!dir.createDirectory()) return false;
    auto xml = apvts.copyState().createXml();   // includes the custom duck curve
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
    auto* meta = parent.createNewChildElement("SSMeta");
    meta->setAttribute("presetName", currentName);
    meta->setAttribute("currentSlot", currentSlot);
    for (int i = 0; i < 2; ++i)
        if (slots[i].isValid())
            if (auto x = slots[i].createXml()) meta->createNewChildElement(i == 0 ? "SlotA" : "SlotB")->addChildElement(x.release());
}

void PresetManager::readExtra(const juce::XmlElement& constParent) {
    auto& parent = const_cast<juce::XmlElement&>(constParent);
    if (auto* meta = parent.getChildByName("SSMeta")) {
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
