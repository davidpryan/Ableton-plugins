#include "Presets.h"
#include "Engine/Song.h"
#include "Params.h"
#include <algorithm>

namespace {
struct Factory {
    const char* name; const char* category;
    int key, scale, tempo, genre;
    float swing;
    const char* verse; const char* chorus; const char* bridge;     // roman numerals, 4 beats each
    const char* arrangement;                                      // I=intro V=verse C=chorus B=bridge O=outro followed by bars
    int chStyle, meStyle, baStyle, drStyle;
    float chDens, meDens, baDens, drDens;
    int contour, span, meOct;
};

const Factory kFactory[] = {
    { "Indie Heartbreak",   "Songwriter", 9, 1, 92, 1, 0.f,   "i bVI bIII bVII", "bVI bVII i i",   "iv bVI V V",       "I2 V8 C8 V8 C8 B4 C8 O2", 6, 0, 1, 7, 0.5f, 0.5f, 0.5f, 0.5f, 0, 12, 0 },
    { "Bedroom Folk",       "Songwriter", 7, 0, 84, 1, 0.f,   "I V vi IV",     "IV I V vi",       "vi IV I V",        "I2 V8 C8 V8 C8 B4 C8 O2", 6, 2, 0, 7, 0.4f, 0.4f, 0.4f, 0.3f, 3, 12, 0 },
    { "Neon Pop",           "Pop",        0, 0, 118, 1, 0.f,  "vi IV I V",     "I V vi IV",       "IV V vi iii",      "I4 V8 C8 V8 C8 B4 C8 O2", 4, 0, 1, 1, 0.8f, 0.7f, 0.7f, 0.7f, 0, 14, 0 },
    { "Dream Hop",          "Pop",        3, 0, 104, 5, 0.3f, "Imaj7 vi7 ii7 V7", "IVmaj7 iii7 vi7 ii7", "ii7 V7 Imaj7 vi7", "I2 V8 C8 V8 C8 B4 C8 O2", 7, 4, 1, 4, 0.5f, 0.5f, 0.6f, 0.5f, 3, 14, 0 },
    { "Late Night Garage",  "Electronic", 6, 1, 135, 8, 0.45f, "i bVI bVII v",   "bVI bVII i i",    "iv bVII bVI V",    "I4 V8 C8 V8 C8 B4 C8 O4", 3, 2, 5, 6, 0.6f, 0.45f, 0.7f, 0.6f, 2, 14, 0 },
    { "Four on the Floor",  "Electronic", 9, 1, 124, 4, 0.f,  "i bVI bIII bVII", "bVI bVII i i",   "iv bVI bIII bVII", "I8 V8 C8 V8 C8 B4 C8 O4", 4, 3, 3, 1, 0.9f, 0.7f, 0.8f, 0.8f, 1, 14, 0 },
    { "Lo-Fi Rain",         "Chill",      2, 0, 78, 5, 0.6f,  "IVmaj7 iii7 vi7 ii7", "Imaj9 IVmaj9 iii7 vi7", "ii7 V7 Imaj7 Imaj7", "I2 V8 C8 V8 C8 B4 C8 O2", 7, 2, 0, 4, 0.4f, 0.35f, 0.4f, 0.4f, 3, 10, 0 },
    { "Neo-Soul Sunday",    "Chill",      5, 0, 88, 6, 0.4f,  "Imaj7 iii7 IVmaj7 V7sus4", "IVmaj7 V7 iii7 vi7", "ii9 V9 Imaj9 Imaj9", "I2 V8 C8 V8 C8 B4 C8 O2", 7, 1, 2, 3, 0.55f, 0.5f, 0.6f, 0.5f, 0, 12, 0 },
    { "Dark Trap Minor",    "Hip-hop",    1, 1, 140, 8, 0.f,  "i bII i bVII", "i bVI v bVII", "i iv i V",         "I2 V8 C8 V8 C8 O4",       0, 2, 6, 2, 0.5f, 0.45f, 0.8f, 0.8f, 4, 10, 0 },
    { "Boom Bap Dusk",      "Hip-hop",    4, 1, 90, 5, 0.5f,  "i7 bVImaj7 bIIImaj7 bVII7", "i9 iv7 bVII7 bIIImaj7", "iv7 bVII7 bIIImaj7 bVImaj7", "I2 V8 C8 V8 C8 B4 C8 O2", 7, 4, 0, 3, 0.5f, 0.4f, 0.5f, 0.6f, 3, 12, 0 },
    { "Cinematic Rise",     "Cinematic",  2, 0, 76, 7, 0.f,   "I iii vi IV", "I V vi iii IV I IV V", "I bVII bVI V", "I4 V8 C8 V8 C8 B4 C16",    0, 0, 0, 5, 0.5f, 0.5f, 0.4f, 0.4f, 1, 18, 0 },
    { "Gospel Sunrise",     "Soul",       10, 0, 72, 9, 0.35f, "I IV I V7",  "IV I V7 I",       "Imaj7 vi7 ii7 V7sus4", "I2 V8 C8 V8 C8 B4 C8 O2", 5, 0, 2, 7, 0.5f, 0.5f, 0.5f, 0.4f, 0, 12, 0 },
    { "Rock Anthem",        "Rock",       4, 7, 126, 2, 0.f,  "I bVII IV I",  "I V IV I",        "vi IV I V",        "I2 V8 C8 V8 C8 B4 C8 O2", 1, 0, 3, 0, 0.7f, 0.6f, 0.8f, 0.8f, 0, 14, 0 },
    { "Jazz Standard",      "Jazz",       10, 0, 120, 3, 0.55f, "ii7 V7 Imaj7 vi7", "Imaj7 IVmaj7 iii7 vi7 ii7 V7 Imaj7 V7", "iii7 vi7 ii7 V7", "I2 V8 C8 V8 C8 O2",   7, 1, 4, 3, 0.5f, 0.5f, 0.6f, 0.5f, 3, 14, 0 },
    { "Ambient Drift",      "Chill",      7, 6, 68, 7, 0.f,   "Imaj7 II I Imaj7", "IVmaj7 I V I", "vi ii I I",    "I4 V8 C8 V8 C8 O4",       0, 2, 0, 5, 0.3f, 0.3f, 0.3f, 0.2f, 3, 12, 0 },
};

int kindFromLetter(char c) {
    switch (c) { case 'I': return sc::SecIntro; case 'V': return sc::SecVerse; case 'C': return sc::SecChorus; case 'B': return sc::SecBridge; case 'O': return sc::SecOutro; default: return sc::SecOff; }
}
int barsIdx(int bars) { for (int i = 0; i < 5; ++i) if (sc::barsFromIndex(i) == bars) return i; return 2; }

std::vector<std::pair<juce::String, float>> valuesFor(const Factory& f) {
    std::vector<std::pair<juce::String, float>> v;
    auto set = [&](const juce::String& id, float x) { v.push_back({ id, x }); };
    set(ids::keyRoot, (float) f.key); set(ids::scale, (float) f.scale); set(ids::tempo, (float) f.tempo);
    set(ids::genre, (float) f.genre); set(ids::swing, f.swing);
    set(ids::part(0, "Style"), (float) f.chStyle); set(ids::part(1, "Style"), (float) f.meStyle);
    set(ids::part(2, "Style"), (float) f.baStyle); set(ids::part(3, "Style"), (float) f.drStyle);
    set(ids::part(0, "Dens"), f.chDens); set(ids::part(1, "Dens"), f.meDens);
    set(ids::part(2, "Dens"), f.baDens); set(ids::part(3, "Dens"), f.drDens);
    set(ids::contour, (float) f.contour); set(ids::melSpan, (float) f.span); set(ids::part(1, "Oct"), (float) f.meOct);
    // arrangement
    const juce::StringArray toks = juce::StringArray::fromTokens(f.arrangement, " ", "");
    for (int i = 0; i < sc::kSections; ++i) {
        if (i < toks.size()) {
            set(ids::secKind(i), (float) kindFromLetter((char) toks[i][0]));
            set(ids::secBars(i), (float) barsIdx(toks[i].substring(1).getIntValue()));
        } else { set(ids::secKind(i), 0.f); set(ids::secBars(i), 2.f); }
    }
    // progressions
    const bool minor = sc::scaleIsMinorish(f.scale);
    const char* progs[] = { f.verse, f.chorus, f.bridge };
    for (int g = 0; g < sc::kProgs; ++g) {
        const juce::StringArray ch = juce::StringArray::fromTokens(progs[g], " ", "");
        const int len = std::clamp(ch.size(), 1, sc::kMaxProgSlots);
        set(ids::progLen(g), (float) len);
        for (int i = 0; i < len; ++i) {
            int off = 0, type = 0;
            if (!sc::parseNumeral(ch[i].toStdString(), off, type, minor)) { off = 0; type = minor ? 1 : 0; }
            set(ids::progRoot(g, i), (float) off); set(ids::progType(g, i), (float) type); set(ids::progBeats(g, i), 4.f);
        }
    }
    // each preset gets its own random feel so presets do not share the same melodies
    const auto h = (int) (juce::String(f.name).hashCode() & 0x3fff);
    for (int p = 0; p < sc::NumParts; ++p) set(ids::part(p, "Seed"), (float) (1 + (h * (p + 3) + 17 * p) % 9000));
    set(ids::seed, (float) (1 + h % 9000));
    return v;
}
}

PresetManager::PresetManager(juce::AudioProcessorValueTreeState& s, juce::UndoManager* u) : apvts(s), undo(u) { rescanUser(); }

int PresetManager::getNumFactory() const { return (int) (sizeof(kFactory) / sizeof(kFactory[0])); }
juce::String PresetManager::getCategory(int i) const { return isFactory(i) ? kFactory[i].category : "User"; }

juce::File PresetManager::getUserFolder() const {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("SongCoach").getChildFile("Presets");
}

void PresetManager::rescanUser() {
    names.clear();
    for (int i = 0; i < getNumFactory(); ++i) names.add(kFactory[i].name);
    numUser = 0;
    auto files = getUserFolder().findChildFiles(juce::File::findFiles, false, "*.xml");
    std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b) { return a.getFileName() < b.getFileName(); });
    for (auto& f : files) { names.add(f.getFileNameWithoutExtension()); ++numUser; }
}

juce::String PresetManager::getCurrentName() const {
    const auto n = apvts.state.getProperty("preset").toString();
    return n.isEmpty() ? juce::String("Init") : n;
}

void PresetManager::resetAllToDefaults() {
    for (auto* p : apvts.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p)) {
            const juce::String id = r->paramID;
            if (id == ids::run || id == ids::followKey || id == ids::perform || id == ids::midiOut || id == ids::synthOn || id == ids::synthVol || id == ids::syncMode || id == ids::loop) continue;
            r->setValueNotifyingHost(r->getDefaultValue());
        }
}

void PresetManager::apply(const std::vector<std::pair<juce::String, float>>& values) {
    if (undo) undo->beginNewTransaction();
    resetAllToDefaults();
    for (auto& [id, v] : values)
        if (auto* p = apvts.getParameter(id)) p->setValueNotifyingHost(p->convertTo0to1(v));
}

void PresetManager::loadIndex(int index) {
    if (index < 0 || index >= names.size()) return;
    if (isFactory(index)) {
        apply(valuesFor(kFactory[index]));
        apvts.state.setProperty("preset", names[index], nullptr);
    } else {
        auto f = getUserFolder().getChildFile(names[index] + ".xml");
        if (auto xml = juce::XmlDocument::parse(f)) {
            auto tree = juce::ValueTree::fromXml(*xml);
            if (tree.isValid() && tree.hasType(apvts.state.getType())) {
                if (undo) undo->beginNewTransaction();
                for (int i = 0; i < tree.getNumChildren(); ++i) {
                    auto c = tree.getChild(i);
                    if (auto* p = apvts.getParameter(c.getProperty("id").toString()))
                        p->setValueNotifyingHost(p->convertTo0to1((float) (double) c.getProperty("value")));
                }
                apvts.state.setProperty("preset", names[index], nullptr);
            }
        }
    }
}

bool PresetManager::loadByName(const juce::String& n) { const int i = names.indexOf(n); if (i < 0) return false; loadIndex(i); return true; }

bool PresetManager::saveUser(const juce::String& rawName) {
    const auto name = juce::File::createLegalFileName(rawName.trim());
    if (name.isEmpty()) return false;
    for (int i = 0; i < getNumFactory(); ++i) if (names[i] == name) return false;
    getUserFolder().createDirectory();
    juce::ValueTree tree(apvts.state.getType());
    for (auto* p : apvts.processor.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*>(p)) {
            juce::ValueTree c("PARAM");
            c.setProperty("id", r->paramID, nullptr);
            c.setProperty("value", (double) r->convertFrom0to1(r->getValue()), nullptr);
            tree.appendChild(c, nullptr);
        }
    auto xml = tree.createXml();
    if (!xml || !xml->writeTo(getUserFolder().getChildFile(name + ".xml"))) return false;
    rescanUser();
    apvts.state.setProperty("preset", name, nullptr);
    return true;
}

bool PresetManager::deleteUser(const juce::String& n) {
    const int i = names.indexOf(n);
    if (i < 0 || isFactory(i)) return false;
    const bool ok = getUserFolder().getChildFile(n + ".xml").deleteFile();
    rescanUser();
    return ok;
}

void PresetManager::next() { const int n = names.size(); if (n) loadIndex((getCurrentIndex() + 1 + n) % n); }
void PresetManager::prev() { const int n = names.size(); if (n) loadIndex((getCurrentIndex() - 1 + n) % n); }
