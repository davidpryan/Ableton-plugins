#include "PresetManager.h"

namespace sc
{
PresetManager::PresetManager (juce::AudioProcessorValueTreeState& s) : apvts (s)
{
    factoryPresets = makeFactoryPresets();
    rescan();
}

juce::File PresetManager::userFolder() const
{
    return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Style Coach").getChildFile ("Presets");
}

static void setParam (juce::AudioProcessorValueTreeState& apvts, int idx, float v)
{
    if (auto* p = apvts.getParameter (kParamDefs[idx].id))
        p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void PresetManager::applyInit()
{
    for (int i = 0; i < kNumParams; ++i)
    {
        if (i == pBypass) continue;
        setParam (apvts, i, kParamDefs[i].def);
    }
    currentName = "Init"; currentCategory = {};
}

void PresetManager::apply (const Preset& pr)
{
    for (int i = 0; i < kNumParams; ++i)
    {
        if (i == pBypass) continue;
        setParam (apvts, i, kParamDefs[i].def);
    }
    for (auto& [idx, v] : pr.values) setParam (apvts, idx, v);
    currentName = pr.name; currentCategory = pr.category;
}

bool PresetManager::saveUser (const juce::String& name, const juce::String& category)
{
    auto clean = juce::File::createLegalFileName (name.trim());
    if (clean.isEmpty()) return false;
    auto dir = userFolder();
    if (! dir.createDirectory()) return false;
    juce::XmlElement xml ("StyleCoachPreset");
    xml.setAttribute ("name", name.trim());
    xml.setAttribute ("category", category.isEmpty() ? "User" : category);
    for (int i = 0; i < kNumParams; ++i)
    {
        if (i == pBypass) continue;
        auto* e = xml.createNewChildElement ("P");
        e->setAttribute ("id", kParamDefs[i].id);
        e->setAttribute ("v", (double) apvts.getRawParameterValue (kParamDefs[i].id)->load());
    }
    const bool ok = dir.getChildFile (clean + ".scpreset").replaceWithText (xml.toString());
    if (ok) { currentName = name.trim(); currentCategory = category; rescan(); }
    return ok;
}

bool PresetManager::deleteUser (const juce::String& name)
{
    auto f = userFolder().getChildFile (juce::File::createLegalFileName (name) + ".scpreset");
    const bool ok = f.deleteFile();
    rescan();
    return ok;
}

void PresetManager::rescan()
{
    userPresets.clear();
    auto files = userFolder().findChildFiles (juce::File::findFiles, false, "*.scpreset");
    files.sort();
    for (auto& f : files)
    {
        if (auto xml = juce::XmlDocument::parse (f))
        {
            if (! xml->hasTagName ("StyleCoachPreset")) continue;
            Preset p; p.isUser = true; p.name = xml->getStringAttribute ("name", f.getFileNameWithoutExtension());
            p.category = xml->getStringAttribute ("category", "User");
            for (auto* e : xml->getChildIterator())
            {
                const int idx = indexOfId (e->getStringAttribute ("id"));
                if (idx >= 0) p.values.push_back ({ idx, (float) e->getDoubleAttribute ("v") });
            }
            userPresets.push_back (std::move (p));
        }
    }
}

juce::StringArray PresetManager::categories() const
{
    juce::StringArray c;
    for (auto& p : factoryPresets) c.addIfNotAlreadyThere (p.category);
    return c;
}
}
