#include "PresetManager.h"
#include "Params.h"

namespace rb
{
PresetManager::PresetManager(juce::AudioProcessorValueTreeState& s) : apvts(s)
{
    int i = 0;
    for (auto& f : getFactoryPresets())
    {
        Entry e; e.name = f.name; e.category = f.category; e.factory = true; e.factoryIndex = i++;
        entries.push_back(e);
    }
    refreshUser();
}

juce::File PresetManager::getUserFolder() const
{
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Retro Box").getChildFile("Presets");
}

void PresetManager::refreshUser()
{
    entries.erase(std::remove_if(entries.begin(), entries.end(), [](const Entry& e) { return !e.factory; }), entries.end());
    auto dir = getUserFolder();
    if (!dir.isDirectory()) return;
    auto files = dir.findChildFiles(juce::File::findFiles, false, "*.rbpreset");
    files.sort();
    for (auto& f : files)
    {
        Entry e; e.factory = false; e.file = f; e.name = f.getFileNameWithoutExtension(); e.category = "User";
        if (auto xml = juce::XmlDocument::parse(f)) e.category = xml->getStringAttribute("rbCategory", "User");
        entries.push_back(e);
    }
}

juce::StringArray PresetManager::getCategories() const
{
    juce::StringArray c;
    for (auto& e : entries) c.addIfNotAlreadyThere(e.category);
    return c;
}

juce::String PresetManager::getCurrentName() const
{
    if (current >= 0 && current < (int) entries.size()) return entries[(size_t) current].name;
    return "Init";
}

void PresetManager::initialise()
{
    for (auto* p : apvts.processor.getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*>(p)) rp->setValueNotifyingHost(rp->getDefaultValue());
    current = -1;
}

void PresetManager::applyValues(const std::vector<std::pair<std::string, float>>& v)
{
    for (auto& kv : v)
        if (auto* p = apvts.getParameter(kv.first))
            p->setValueNotifyingHost(p->convertTo0to1(kv.second));
}

void PresetManager::load(int index)
{
    if (index < 0 || index >= (int) entries.size()) return;
    auto& e = entries[(size_t) index];
    if (e.factory)
    {
        initialise();
        applyValues(getFactoryPresets()[(size_t) e.factoryIndex].values);
    }
    else if (auto xml = juce::XmlDocument::parse(e.file))
    {
        auto vt = juce::ValueTree::fromXml(*xml);
        if (vt.isValid()) apvts.replaceState(vt);
    }
    current = index;
}

void PresetManager::setCurrentByName(const juce::String& name)
{
    current = -1;
    for (size_t i = 0; i < entries.size(); ++i)
        if (entries[i].name == name) { current = (int) i; break; }
}

void PresetManager::next() { if (!entries.empty()) load((current + 1) % (int) entries.size()); }
void PresetManager::prev() { if (!entries.empty()) load((current <= 0 ? (int) entries.size() : current) - 1); }

bool PresetManager::saveUser(const juce::String& name, const juce::String& category)
{
    auto dir = getUserFolder();
    if (!dir.createDirectory().wasOk()) return false;
    auto safe = juce::File::createLegalFileName(name.trim());
    if (safe.isEmpty()) return false;
    auto state = apvts.copyState();
    auto xml = state.createXml();
    if (xml == nullptr) return false;
    xml->setAttribute("rbCategory", category);
    auto file = dir.getChildFile(safe + ".rbpreset");
    if (!xml->writeTo(file)) return false;
    refreshUser();
    for (size_t i = 0; i < entries.size(); ++i) if (!entries[i].factory && entries[i].file == file) current = (int) i;
    return true;
}

void PresetManager::deleteUser(int index)
{
    if (index < 0 || index >= (int) entries.size() || entries[(size_t) index].factory) return;
    entries[(size_t) index].file.deleteFile();
    current = -1;
    refreshUser();
}

void PresetManager::toggleAB()
{
    slots[slotB ? 1 : 0] = apvts.copyState();
    slotB = !slotB;
    auto& other = slots[slotB ? 1 : 0];
    if (other.isValid()) apvts.replaceState(other.createCopy());
}

void PresetManager::copyToOther() { slots[slotB ? 0 : 1] = apvts.copyState(); }
}
