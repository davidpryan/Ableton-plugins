#pragma once
#include "PluginProcessor.h"

namespace presets
{
struct Factory
{
    juce::String name, category;
    std::vector<std::pair<juce::String, float>> values;   // parameter id -> real value
};
const std::vector<Factory>& factory();

void resetToDefaults (PrismEqProcessor&);
void applyFactory (PrismEqProcessor&, int index);

juce::File userDir();
juce::Array<juce::File> userPresets();
bool saveUser (PrismEqProcessor&, const juce::String& name);
bool loadUser (PrismEqProcessor&, const juce::File&);
} // namespace presets
