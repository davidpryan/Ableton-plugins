// Chord Engine - factory + user preset manager and A/B compare slots.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

class PresetManager {
public:
    explicit PresetManager(juce::AudioProcessorValueTreeState& state, juce::UndoManager* undo = nullptr);

    juce::StringArray getNames() const;          // factory first, then user presets
    int  getNumFactory() const;
    int  getNumPresets() const { return names.size(); }
    bool isFactory(int index) const { return index >= 0 && index < getNumFactory(); }
    juce::String getCategory(int index) const;
    juce::StringArray getCategories() const;     // distinct categories in order, "User" last if any
    void loadIndex(int index);
    bool loadByName(const juce::String& name);
    bool saveUser(const juce::String& name);     // Documents/ChordEngine/Presets/<name>.xml
    bool deleteUser(const juce::String& name);
    void next();
    void prev();
    juce::String getCurrentName() const { return currentName; }
    int  getCurrentIndex() const { return currentIndex; }
    void setCurrentName(const juce::String& n);
    juce::File getUserFolder() const;
    void rescanUser();

    // A/B compare
    void storeSlot(int slot);
    void recallSlot(int slot);
    int  currentSlot = 0;
    bool slotHasData(int slot) const { return slot >= 0 && slot < 2 && slots[slot].isValid(); }

    // persistence of the manager itself (names + slots) inside plug-in state
    void writeExtra(juce::XmlElement& parent) const;
    void readExtra(const juce::XmlElement& parent);

    static void setMapData(juce::AudioProcessorValueTreeState&, juce::UndoManager*, const juce::String& data);

private:
    struct Entry { juce::String name, category; std::vector<std::pair<juce::String, float>> values; int mapSet = -1; };
    void applyValues(const std::vector<std::pair<juce::String, float>>& values);
    void resetAllToDefaults();
    void loadUserFile(const juce::File& f);
    static const std::vector<Entry>& factory();

    juce::AudioProcessorValueTreeState& apvts;
    juce::UndoManager* undo;
    juce::StringArray names;
    juce::StringArray userNames;
    juce::String currentName = "Init";
    int currentIndex = -1;
    juce::ValueTree slots[2];
};
