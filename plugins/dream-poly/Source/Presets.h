#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <vector>

namespace dp
{
    struct FactoryPreset
    {
        const char* name;
        const char* category;
        std::vector<std::pair<const char*, float>> values; // overrides on top of the default patch
    };

    const std::vector<FactoryPreset>& factoryPresets();
    // Resets every parameter to its default, then applies the preset's overrides.
    void applyPreset (juce::AudioProcessorValueTreeState&, const FactoryPreset&);
    void resetToDefaults (juce::AudioProcessorValueTreeState&);
}
