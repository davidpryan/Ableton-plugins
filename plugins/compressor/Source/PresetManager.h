#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"

namespace cmp
{
struct Preset
{
    juce::String name, category;
    std::vector<std::pair<int, float>> values;      // parameter index -> value (everything else = default)
    bool isUser = false;
};

std::vector<Preset> makeFactoryPresets();

class PresetManager
{
public:
    explicit PresetManager (juce::AudioProcessorValueTreeState& s);

    const std::vector<Preset>& factory() const noexcept { return factoryPresets; }
    const std::vector<Preset>& user() const noexcept    { return userPresets; }
    juce::StringArray categories() const;

    void apply (const Preset& p);
    void applyInit();
    bool saveUser (const juce::String& name, const juce::String& category);
    bool deleteUser (const juce::String& name);
    void rescan();
    juce::File userFolder() const;

    juce::String currentName = "Init";
    juce::String currentCategory;

private:
    juce::AudioProcessorValueTreeState& apvts;
    std::vector<Preset> factoryPresets, userPresets;
};
}
