#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <utility>
#include <vector>

namespace dtp {
int numFactory();
juce::String factoryName(int index);
// Parameter values a factory preset sets on top of the defaults.
std::vector<std::pair<juce::String, float>> factoryValues(int index);
juce::File userDirectory();
} // namespace dtp
