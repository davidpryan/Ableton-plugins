// Factory presets.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace factory {
int size();
juce::String name(int);
void load(juce::AudioProcessorValueTreeState&, int);
}
