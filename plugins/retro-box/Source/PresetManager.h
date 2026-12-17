#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "FactoryPresets.h"

namespace rb
{
// Factory presets + user presets (XML files in Documents/Retro Box/Presets) + A/B compare.
class PresetManager
{
public:
    struct Entry { juce::String name, category; bool factory = true; juce::File file; int factoryIndex = -1; };

    explicit PresetManager(juce::AudioProcessorValueTreeState& s);

    const std::vector<Entry>& getEntries() const { return entries; }
    juce::StringArray getCategories() const;
    int  getCurrentIndex() const { return current; }          // -1 = none/modified init
    juce::String getCurrentName() const;
    void load(int index);                                     // message thread
    void next();  void prev();
    bool saveUser(const juce::String& name, const juce::String& category = "User"); // returns false on failure
    void deleteUser(int index);
    void refreshUser();
    void initialise();                                        // reset every parameter to default
    void setCurrentByName(const juce::String& name);          // after state restore (no parameter changes)

    // A/B compare: two full state slots, active one is live.
    bool isB() const { return slotB; }
    void toggleAB();                                          // stores live state in current slot, recalls other
    void copyToOther();                                       // copy live state into the inactive slot

    juce::File getUserFolder() const;
private:
    void applyValues(const std::vector<std::pair<std::string,float>>& v);
    juce::AudioProcessorValueTreeState& apvts;
    std::vector<Entry> entries;
    int current = -1;
    bool slotB = false;
    juce::ValueTree slots[2];
};
}
