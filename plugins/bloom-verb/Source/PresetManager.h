#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>

namespace bloom
{
    struct FactoryPreset
    {
        const char* name;
        const char* category;                                   // e.g. "Shimmer", "Vintage", "Natural", "Space", "Convolution", "Reverse", "Sound Design"
        std::vector<std::pair<const char*, float>> values;      // param ID -> REAL value (choice = index, bool = 0/1). Unlisted params reset to default.
    };
    /** Implemented in FactoryPresets.cpp. */
    const std::vector<FactoryPreset>& getFactoryPresets();

    struct PresetInfo { juce::String name, category; bool factory = true; juce::File file; };

    /** Factory + user presets. User presets are XML files in Documents/BloomVerb/Presets. */
    class PresetManager
    {
    public:
        explicit PresetManager (juce::AudioProcessorValueTreeState& s);
        const std::vector<PresetInfo>& getAll() const { return presets; }
        int  getCurrentIndex() const { return current; }
        juce::String getCurrentName() const { return current >= 0 ? presets[(size_t) current].name : currentName; }
        bool isModifiedSinceLoad() const;
        void loadIndex (int index);
        void next();
        void previous();
        bool saveUser (const juce::String& name, const juce::String& category);
        bool deleteUser (int index);
        void rescan();
        juce::File getUserFolder() const;
        void setCurrentName (const juce::String& n);   // used when restoring session state
        std::function<void()> onPresetChanged;          // called on message thread
    private:
        void applyValues (const std::vector<std::pair<const char*, float>>&);
        juce::AudioProcessorValueTreeState& apvts;
        std::vector<PresetInfo> presets;
        int current = -1;
        juce::String currentName = "Init";
        std::vector<float> loadedValues;
    };
}
