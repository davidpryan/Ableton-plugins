// Song Coach - factory + user preset manager.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

class PresetManager {
public:
    explicit PresetManager(juce::AudioProcessorValueTreeState& state, juce::UndoManager* undo = nullptr);

    juce::StringArray getNames() const { return names; }
    int  getNumFactory() const;
    int  getNumPresets() const { return names.size(); }
    bool isFactory(int index) const { return index >= 0 && index < getNumFactory(); }
    juce::String getCategory(int index) const;
    void loadIndex(int index);
    bool loadByName(const juce::String& name);
    bool saveUser(const juce::String& name);       // Documents/SongCoach/Presets/<name>.xml
    bool deleteUser(const juce::String& name);
    void next();
    void prev();
    juce::String getCurrentName() const;
    int  getCurrentIndex() const { return names.indexOf(getCurrentName()); }
    juce::File getUserFolder() const;
    void rescanUser();

private:
    void resetAllToDefaults();
    void apply(const std::vector<std::pair<juce::String, float>>& values);
    juce::AudioProcessorValueTreeState& apvts;
    juce::UndoManager* undo;
    juce::StringArray names;
    int numUser = 0;
};
