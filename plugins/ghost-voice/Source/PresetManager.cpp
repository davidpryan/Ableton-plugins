#include "PresetManager.h"
#include "FactoryPresets.h"
#include "Parameters.h"

namespace gv
{
namespace
{
const char* const kExt = ".gvpreset";

bool isPerformanceParam (const juce::String& id)
{
    return id == pid::morph || id == pid::morphOn || id == pid::freeze;
}

juce::Array<juce::RangedAudioParameter*> getParams (juce::AudioProcessorValueTreeState& apvts)
{
    juce::Array<juce::RangedAudioParameter*> r;
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (p))
            r.add (rp);
    return r;
}

float defaultReal (juce::RangedAudioParameter& p)
{
    return p.convertFrom0to1 (p.getDefaultValue());
}
} // namespace

PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : apvts (s) {}

int PresetManager::getNumFactoryPresets() const { return (int) factoryPresets().size(); }

juce::String PresetManager::getFactoryName (int i) const
{
    auto& f = factoryPresets();
    return juce::isPositiveAndBelow (i, (int) f.size()) ? juce::String (f[(size_t) i].name) : juce::String();
}

juce::String PresetManager::getFactoryCategory (int i) const
{
    auto& f = factoryPresets();
    return juce::isPositiveAndBelow (i, (int) f.size()) ? juce::String (f[(size_t) i].category) : juce::String();
}

juce::StringArray PresetManager::getCategories() const
{
    juce::StringArray c;
    for (auto& f : factoryPresets())
        c.addIfNotAlreadyThere (f.category);
    c.add ("User");
    return c;
}

juce::File PresetManager::getUserPresetFolder()
{
    auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
                   .getChildFile ("OlAudio").getChildFile ("Ghost Voice").getChildFile ("Presets");
    dir.createDirectory();
    return dir;
}

void PresetManager::applyValues (const std::vector<Entry>& values)
{
    loading = true;
    for (auto* p : getParams (apvts))
    {
        const auto id = p->getParameterID();
        float v = defaultReal (*p);
        if (! isPerformanceParam (id))
            for (auto& e : values)
                if (e.id == id) { v = e.value; break; }

        const auto range = p->getNormalisableRange();
        v = juce::jlimit (range.start, range.end, v);
        const float norm = p->convertTo0to1 (v);
        p->beginChangeGesture();
        p->setValueNotifyingHost (norm);
        p->endChangeGesture();
    }
    loading = false;
}

void PresetManager::finishLoad (const juce::String& name, int factoryIndex, const juce::File& userFile)
{
    currentName = name;
    currentFactory = factoryIndex;
    currentUserFile = userFile.getFileName();
    forcedDirty = false;
    snapshotPending = true;   // snapshot lazily so host-side value updates have settled
    takeSnapshot();
    notifyChanged();
}

void PresetManager::takeSnapshot() const
{
    snapshot.clear();
    for (auto* p : getParams (apvts))
        snapshot.push_back (p->getValue());
    snapshotPending = false;
}

void PresetManager::notifyChanged()
{
    if (! onPresetChanged)
        return;
    if (juce::MessageManager::getInstance()->isThisTheMessageThread())
        onPresetChanged();
    else
        juce::MessageManager::callAsync ([cb = onPresetChanged] { if (cb) cb(); });
}

void PresetManager::loadFactoryPreset (int index)
{
    auto& f = factoryPresets();
    if (! juce::isPositiveAndBelow (index, (int) f.size()))
        return;

    std::vector<Entry> v;
    for (auto& kv : f[(size_t) index].params)
        v.push_back ({ kv.id, kv.value });
    applyValues (v);
    finishLoad (f[(size_t) index].name, index, {});
}

juce::Array<juce::File> PresetManager::getUserPresets() const
{
    auto files = getUserPresetFolder().findChildFiles (juce::File::findFiles, false, juce::String ("*") + kExt);
    struct Cmp { static int compareElements (const juce::File& a, const juce::File& b)
                 { return a.getFileNameWithoutExtension().compareNatural (b.getFileNameWithoutExtension()); } } cmp;
    files.sort (cmp);
    return files;
}

bool PresetManager::saveUserPreset (const juce::String& name)
{
    auto clean = juce::File::createLegalFileName (name.trim()).trim();
    clean = clean.replaceCharacters (".", " ").trim();
    if (clean.isEmpty())
        return false;

    juce::XmlElement root ("GhostVoicePreset");
    root.setAttribute ("name", clean);
    root.setAttribute ("version", "1");
    for (auto* p : getParams (apvts))
    {
        const auto id = p->getParameterID();
        if (isPerformanceParam (id))
            continue;
        auto* e = root.createNewChildElement ("Param");
        e->setAttribute ("id", id);
        e->setAttribute ("value", (double) p->convertFrom0to1 (p->getValue()));
    }

    auto file = getUserPresetFolder().getChildFile (clean + kExt);
    if (! root.writeTo (file))
        return false;

    finishLoad (clean, -1, file);
    return true;
}

bool PresetManager::loadUserPreset (const juce::File& file)
{
    auto xml = juce::XmlDocument::parse (file);
    if (xml == nullptr || ! xml->hasTagName ("GhostVoicePreset"))
        return false;

    std::vector<Entry> v;
    for (auto* e : xml->getChildWithTagNameIterator ("Param"))
        if (e->hasAttribute ("id") && e->hasAttribute ("value"))
            v.push_back ({ e->getStringAttribute ("id"), (float) e->getDoubleAttribute ("value") });

    applyValues (v);
    auto name = xml->getStringAttribute ("name", file.getFileNameWithoutExtension());
    finishLoad (name.isEmpty() ? file.getFileNameWithoutExtension() : name, -1, file);
    return true;
}

bool PresetManager::deleteUserPreset (const juce::File& file)
{
    if (file.getFileExtension() != kExt || ! file.isAChildOf (getUserPresetFolder()))
        return false;
    const bool wasCurrent = currentFactory < 0 && file.getFileName() == currentUserFile;
    if (! file.deleteFile())
        return false;
    if (wasCurrent)
        currentUserFile.clear();
    notifyChanged();
    return true;
}

static void step (PresetManager& pm, int dir, int curFactory, const juce::String& curUser)
{
    const int nf = pm.getNumFactoryPresets();
    auto users = pm.getUserPresets();
    const int total = nf + users.size();
    if (total == 0)
        return;

    int pos = -1;
    if (curFactory >= 0)
        pos = curFactory;
    else
        for (int i = 0; i < users.size(); ++i)
            if (users[i].getFileName() == curUser) { pos = nf + i; break; }

    int next = pos < 0 ? (dir > 0 ? 0 : total - 1) : (pos + dir + total) % total;
    if (next < nf)
        pm.loadFactoryPreset (next);
    else
        pm.loadUserPreset (users[next - nf]);
}

void PresetManager::loadNext()     { step (*this, +1, currentFactory, currentUserFile); }
void PresetManager::loadPrevious() { step (*this, -1, currentFactory, currentUserFile); }

juce::String PresetManager::getCurrentPresetName() const { return currentName; }
int PresetManager::getCurrentFactoryIndex() const { return currentFactory; }

bool PresetManager::isCurrentPresetDirty() const
{
    if (forcedDirty.load())
        return true;
    if (loading)
        return false;
    if (snapshotPending)
        takeSnapshot();

    auto params = getParams (apvts);
    if ((size_t) params.size() != snapshot.size())
        return true;
    for (int i = 0; i < params.size(); ++i)
        if (std::abs (params[i]->getValue() - snapshot[(size_t) i]) > 1.0e-4f)
            return true;
    return false;
}

void PresetManager::writeToState (juce::ValueTree& state) const
{
    state.setProperty ("gvPresetName", currentName, nullptr);
    state.setProperty ("gvPresetIndex", currentFactory, nullptr);
    state.setProperty ("gvPresetUser", currentUserFile, nullptr);
    state.setProperty ("gvPresetDirty", isCurrentPresetDirty(), nullptr);
}

void PresetManager::readFromState (const juce::ValueTree& state)
{
    if (! state.hasProperty ("gvPresetName"))
        return;
    currentName = state.getProperty ("gvPresetName").toString();
    currentFactory = (int) state.getProperty ("gvPresetIndex", -1);
    currentUserFile = state.getProperty ("gvPresetUser").toString();
    if (currentFactory >= getNumFactoryPresets())
        currentFactory = -1;
    forcedDirty = (bool) state.getProperty ("gvPresetDirty", false);
    snapshotPending = true;
    notifyChanged();
}
} // namespace gv
