#pragma once

#include "../params/Parameters.h"
#include "../dsp/Modulation.h"
#include "../dsp/fx/FxRack.h"

namespace tessera::ui::help
{
/** Short friendly description of a parameter (1-2 sentences). Never empty. */
juce::String forParam (PID p);
/** Description of a parameter group ("Osc A", "Filter 1", "Distortion"...). */
juce::String forGroup (const juce::String& group);
/** Description of one choice of a choice parameter (warp mode, filter type...). Empty if none. */
juce::String forChoice (PID p, int choiceIndex);
juce::String forModSource (ModSource s);
juce::String forFx (FxType t);
/** Misc UI elements: "modmatrix", "presets", "ab", "scope", "keyboard", "lfoeditor", "enveditor", "macros", "routing" ... */
juce::String forTopic (const juce::String& topic);
/** Text used for the tooltip of a parameter control: "Name - help". */
juce::String tooltipFor (PID p);
}
