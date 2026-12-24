// Factory presets: parameter values over the defaults. Routing and monitoring controls are left alone.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace factory {
int size();
juce::String name(int index);
void load(juce::AudioProcessorValueTreeState&, int index);
}
