#include "PresetManager.h"
#include "Params.h"

namespace bloom
{
PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : apvts (s) { rescan(); }

juce::File PresetManager::getUserFolder() const
{
    auto f = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("BloomVerb").getChildFile ("Presets");
    f.createDirectory();
    return f;
}

void PresetManager::rescan()
{
    const juce::String keepName = getCurrentName();
    presets.clear();
    for (const auto& fp : getFactoryPresets())
        presets.push_back ({ fp.name, fp.category, true, {} });
    auto files = getUserFolder().findChildFiles (juce::File::findFiles, false, "*.bvpreset");
    std::sort (files.begin(), files.end(), [] (const juce::File& a, const juce::File& b) { return a.getFileName().compareIgnoreCase (b.getFileName()) < 0; });
    for (const auto& f : files)
    {
        if (auto xml = juce::parseXML (f))
            presets.push_back ({ xml->getStringAttribute ("presetName", f.getFileNameWithoutExtension()),
                                 xml->getStringAttribute ("presetCategory", "User"), false, f });
    }
    current = -1;
    for (size_t i = 0; i < presets.size(); ++i) if (presets[i].name == keepName) { current = (int) i; break; }
    if (current < 0) currentName = keepName;
}

static std::vector<float> snapshot (juce::AudioProcessor& p)
{
    std::vector<float> v;
    for (auto* prm : p.getParameters()) v.push_back (prm->getValue());
    return v;
}

void PresetManager::applyValues (const std::vector<std::pair<const char*, float>>& values)
{
    for (auto* base : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (base))
            rp->setValueNotifyingHost (rp->getDefaultValue());
    for (const auto& kv : values)
        if (auto* rp = apvts.getParameter (kv.first))
            rp->setValueNotifyingHost (rp->convertTo0to1 (kv.second));
}

void PresetManager::loadIndex (int index)
{
    if (index < 0 || index >= (int) presets.size()) return;
    const auto& info = presets[(size_t) index];
    if (apvts.undoManager) apvts.undoManager->beginNewTransaction ("Load preset");
    if (info.factory)
    {
        for (const auto& fp : getFactoryPresets())
            if (info.name == fp.name && info.category == fp.category) { applyValues (fp.values); break; }
    }
    else if (auto xml = juce::parseXML (info.file))
    {
        auto vt = juce::ValueTree::fromXml (*xml->getChildByName (apvts.state.getType()));
        for (auto* base : apvts.processor.getParameters())
            if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (base))
            {
                auto child = vt.getChildWithProperty ("id", rp->paramID);
                const float v = child.isValid() ? (float) child.getProperty ("value") : rp->convertFrom0to1 (rp->getDefaultValue());
                rp->setValueNotifyingHost (rp->convertTo0to1 (v));
            }
    }
    current = index; currentName = info.name;
    loadedValues = snapshot (apvts.processor);
    if (onPresetChanged) onPresetChanged();
}

bool PresetManager::isModifiedSinceLoad() const
{
    if (loadedValues.empty()) return false;
    const auto now = snapshot (apvts.processor);
    if (now.size() != loadedValues.size()) return true;
    for (size_t i = 0; i < now.size(); ++i) if (std::abs (now[i] - loadedValues[i]) > 1.0e-4f) return true;
    return false;
}

void PresetManager::next()     { if (! presets.empty()) loadIndex ((current + 1) % (int) presets.size()); }
void PresetManager::previous() { if (! presets.empty()) loadIndex (current <= 0 ? (int) presets.size() - 1 : current - 1); }

bool PresetManager::saveUser (const juce::String& name, const juce::String& category)
{
    const auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto root = std::make_unique<juce::XmlElement> ("BloomPreset");
    root->setAttribute ("presetName", name.trim());
    root->setAttribute ("presetCategory", category.isEmpty() ? "User" : category);
    root->setAttribute ("version", 1);
    root->addChildElement (apvts.copyState().createXml().release());
    const auto file = getUserFolder().getChildFile (clean + ".bvpreset");
    if (! root->writeTo (file)) return false;
    currentName = name.trim();
    rescan();
    loadedValues = snapshot (apvts.processor);
    if (onPresetChanged) onPresetChanged();
    return true;
}

bool PresetManager::deleteUser (int index)
{
    if (index < 0 || index >= (int) presets.size() || presets[(size_t) index].factory) return false;
    const bool ok = presets[(size_t) index].file.deleteFile();
    rescan();
    return ok;
}

void PresetManager::setCurrentName (const juce::String& n)
{
    currentName = n; current = -1;
    for (size_t i = 0; i < presets.size(); ++i) if (presets[i].name == n) { current = (int) i; break; }
    loadedValues = snapshot (apvts.processor);
}
} // namespace bloom
