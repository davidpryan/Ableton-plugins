// Riff and Step - factory + user presets and A/B compare. A preset = parameter values + the step Pattern.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine/RiffEngine.h"

class RiffStepProcessor;

class PresetManager {
public:
    PresetManager(juce::AudioProcessorValueTreeState& state, RiffStepProcessor& owner, juce::UndoManager* undo = nullptr);

    juce::StringArray getNames() const;          // factory first, then user presets
    int  getNumFactory() const;
    int  getNumPresets() const { return names.size(); }
    bool isFactory(int index) const { return index >= 0 && index < getNumFactory(); }
    juce::String getCategory(int index) const;   // factory category or "User"
    juce::StringArray getCategories() const;     // distinct categories in display order
    void loadIndex(int index);                   // sets params AND the pattern (owner.setPattern)
    bool loadByName(const juce::String& name);
    bool saveUser(const juce::String& name);     // Documents/RiffAndStep/Presets/<name>.rsp (XML)
    bool deleteUser(const juce::String& name);
    void next();
    void prev();
    juce::String getCurrentName() const { return currentName; }
    int  getCurrentIndex() const { return currentIndex; }
    void setCurrentName(const juce::String& n);
    juce::File getUserFolder() const;
    void rescanUser();

    // A/B compare (parameters + pattern)
    void storeSlot(int slot);
    void recallSlot(int slot);                   // first recall of an empty slot stores current
    int  currentSlot = 0;
    bool slotHasData(int slot) const { return slot >= 0 && slot < 2 && slotValid[slot]; }

    // persistence of the manager itself (names + slots) inside plug-in state
    void writeExtra(juce::XmlElement& parent) const;
    void readExtra(juce::XmlElement& parent);    // removes its own child elements from parent

private:
    struct Entry { juce::String name, category; std::vector<std::pair<juce::String, float>> values; rs::Pattern pattern; };
    void applyValues(const std::vector<std::pair<juce::String, float>>& values);
    void resetAllToDefaults();
    void loadUserFile(const juce::File& f);
    static const std::vector<Entry>& factory();

    juce::AudioProcessorValueTreeState& apvts;
    RiffStepProcessor& owner;
    juce::UndoManager* undo;
    juce::StringArray names, userNames;
    juce::String currentName = "Init";
    int currentIndex = -1;
    juce::ValueTree slots[2];
    bool slotValid[2] { false, false };
    rs::Pattern slotPattern[2];
};
