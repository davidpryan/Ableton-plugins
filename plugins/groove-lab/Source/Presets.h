// Groove Lab - factory + user preset manager and A/B compare slots.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

class PresetManager {
public:
    explicit PresetManager(juce::AudioProcessorValueTreeState& state, juce::UndoManager* undo = nullptr);

    juce::StringArray getNames() const;          // factory first, then user presets
    int  getNumFactory() const;
    int  getNumPresets() const { return names.size(); }
    bool isFactory(int index) const { return index >= 0 && index < getNumFactory(); }
    juce::String getCategory(int index) const;
    void loadIndex(int index);
    bool loadByName(const juce::String& name);
    bool saveUser(const juce::String& name);     // writes XML to Documents/GrooveLab/Presets
    bool deleteUser(const juce::String& name);
    void next();
    void prev();
    juce::String getCurrentName() const { return currentName; }
    int  getCurrentIndex() const { return currentIndex; }
    void setCurrentName(const juce::String& n);
    juce::File getUserFolder() const;
    void rescanUser();

    // A/B compare (snapshots include the pattern bank)
    void storeSlot(int slot);
    void recallSlot(int slot);
    int  currentSlot = 0;
    bool slotHasData(int slot) const { return slot >= 0 && slot < 2 && slots[slot].isValid(); }

    void writeExtra(juce::XmlElement& parent) const;
    void readExtra(const juce::XmlElement& parent);

    // set by the processor: regenerates patterns after a factory preset changed the generator settings,
    // and re-baselines the live-generate watcher after any load.
    std::function<void()> onFactoryLoaded;
    std::function<void()> onAnyLoaded;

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
