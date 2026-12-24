// Drum Lanes factory kits of patterns, and user preset files.
#pragma once
#include "Engine/LaneEngine.h"
#include <juce_core/juce_core.h>

namespace dlp {

int numFactory();
juce::String factoryName(int index);
// Fills bank and shuffle (0..1) with factory preset `index`.
void loadFactory(int index, dl::Bank& bank, float& shuffle);

juce::File userFolder();                         // Documents/DrumLanes/Presets
juce::Array<juce::File> userFiles();
bool saveUser(const juce::String& name, const dl::Bank& bank, float shuffle);
bool loadUser(const juce::File& file, dl::Bank& bank, float& shuffle);

} // namespace dlp
