#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <functional>
#include "Morph.h"

namespace mist
{
    struct FactoryPreset
    {
        const char* name;
        const char* category;                 // Clouds, Textures, Echo/Crystal, Freeze/Pads, Rhythmic, Sample, Init
        ValueList values;                     // param ID -> REAL value. Unlisted params reset to default.
        std::array<ValueList, 4> corners;     // morph corner overrides A..D on top of the knob values (used when morphOn = 1)
    };
    /** Implemented in FactoryPresets.cpp. */
    const std::vector<FactoryPreset>& getFactoryPresets();

    struct PresetInfo { juce::String name, category; bool factory = true; juce::File file; };

    /** Factory + user presets. User presets are *.gmpreset XML files in Documents/OlAudio/Granular Mist/Presets. */
    class PresetManager
    {
    public:
        PresetManager (juce::AudioProcessorValueTreeState& s, MorphState& m);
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
        juce::StringArray getCategories() const;        // in display order

        std::function<void()> onPresetChanged;                       // called on the message thread
        std::function<juce::String()> getSamplePath;                  // provided by the processor
        std::function<void (const juce::String&)> onLoadSamplePath;   // asks the processor to load a file
    private:
        void resetToDefaults();
        void applyValues (const ValueList&);
        juce::AudioProcessorValueTreeState& apvts;
        MorphState& morph;
        std::vector<PresetInfo> presets;
        int current = -1;
        juce::String currentName = "Init";
        std::vector<float> loadedValues;
    };
}
