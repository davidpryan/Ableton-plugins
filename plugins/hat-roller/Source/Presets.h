// Hat Roller - factory + user preset manager and A/B compare slots.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

class PresetManager {
public:
    explicit PresetManager(juce::AudioProcessorValueTreeState& state, juce::UndoManager* undo = nullptr);

    juce::StringArray getNames() const;          // factory first, then user presets
    int  getNumFactory() const;
    int  getNumPresets() const { return names.size(); }
    bool isFactory(int index) const { return index >= 0 && index < getNumFactory(); }
    juce::String getCategory(int index) const;   // "Trap", "Drill", ... or "User"
    void loadIndex(int index);
    bool loadByName(const juce::String& name);
    bool saveUser(const juce::String& name);     // writes XML to Documents/HatRoller/Presets
    bool deleteUser(const juce::String& name);
    void next();
    void prev();
    juce::String getCurrentName() const { return currentName; }
    int  getCurrentIndex() const { return currentIndex; }
    void setCurrentName(const juce::String& n);  // used by state restore
    juce::File getUserFolder() const;
    void rescanUser();

    // Beat school: loads the genre's hat pattern at a lesson step (0..3; 3 = the full groove) as a fresh patch.
    void applyLessonStep(int genre, int step);

    // A/B compare
    void storeSlot(int slot);        // snapshot current parameters into slot 0/1
    void recallSlot(int slot);       // restore snapshot (first recall of an empty slot stores current)
    int  currentSlot = 0;
    bool slotHasData(int slot) const { return slot >= 0 && slot < 2 && slots[slot].isValid(); }

    // persistence of the manager itself (names + slots) inside plug-in state
    void writeExtra(juce::XmlElement& parent) const;
    void readExtra(const juce::XmlElement& parent);

private:
    struct Entry { juce::String name, category; std::vector<std::pair<juce::String, float>> values; };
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
