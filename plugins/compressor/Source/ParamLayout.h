#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Params.h"

namespace cmp
{
juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
/** One-line help shown when hovering a control. */
juce::String getParamHelp (int index);
/** Text for a parameter value, as shown on knobs. */
juce::String formatValue (int index, float v);
}
