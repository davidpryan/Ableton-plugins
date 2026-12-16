#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

// Parameter IDs are part of the saved-state contract: NEVER rename or remove after release.
namespace bloom::ids
{
    // --- core (first 8 get the first slots in Live's Configure / Push) ---
    inline constexpr const char* mode      = "mode";
    inline constexpr const char* mix       = "mix";
    inline constexpr const char* decay     = "decay";
    inline constexpr const char* size      = "size";
    inline constexpr const char* predelay  = "predelay";
    inline constexpr const char* shim1     = "shim1";
    inline constexpr const char* bloom     = "bloom";
    inline constexpr const char* freeze    = "freeze";
    // --- tone / space ---
    inline constexpr const char* diffusion = "diffusion";
    inline constexpr const char* modDepth  = "modDepth";
    inline constexpr const char* modRate   = "modRate";
    inline constexpr const char* hiDamp    = "hiDamp";
    inline constexpr const char* bassMult  = "bassMult";
    inline constexpr const char* lowCut    = "lowCut";
    inline constexpr const char* highCut   = "highCut";
    inline constexpr const char* duck      = "duck";
    inline constexpr const char* width     = "width";
    inline constexpr const char* output    = "output";
    inline constexpr const char* kill      = "kill";
    // --- shimmer ---
    inline constexpr const char* pitch1    = "pitch1";
    inline constexpr const char* pitch2    = "pitch2";
    inline constexpr const char* shim2     = "shim2";
    inline constexpr const char* shimTone  = "shimTone";
    // --- vintage ---
    inline constexpr const char* vintType  = "vintType";
    inline constexpr const char* age       = "age";
    // --- natural ---
    inline constexpr const char* roomType  = "roomType";
    inline constexpr const char* erLevel   = "erLevel";
    // --- space ---
    inline constexpr const char* gravity   = "gravity";
    // --- convolution ---
    inline constexpr const char* irSelect  = "irSelect";
    inline constexpr const char* irStretch = "irStretch";
    inline constexpr const char* irLength  = "irLength";
    // --- reverse swell ---
    inline constexpr const char* swellTime = "swellTime";
    inline constexpr const char* swellSync = "swellSync";
    inline constexpr const char* swellDiv  = "swellDiv";
    inline constexpr const char* swellShape= "swellShape";
    // --- wave 2 classic modes ---
    inline constexpr const char* character = "character";
    inline constexpr const char* springs   = "springs";
    inline constexpr const char* springTension = "springTension";
    inline constexpr const char* springDrip = "springDrip";
    inline constexpr const char* gateShape = "gateShape";
    inline constexpr const char* gateTime  = "gateTime";
    inline constexpr const char* gateThresh= "gateThresh";
    inline constexpr const char* digiType  = "digiType";
    inline constexpr const char* autoRise  = "autoRise";
    inline constexpr const char* autoSens  = "autoSens";
    inline constexpr const char* autoDry   = "autoDry";
}

namespace bloom
{
    // Append only: the Mode parameter stores the index in saved sets.
    inline const juce::StringArray modeNames     { "Shimmer", "Vintage", "Natural", "Space", "Convolution", "Reverse",
                                                   "Plate", "Room", "Chamber", "Spring", "Gated", "80s Digital", "Huge Space", "Auto-Swell" };
    inline constexpr int numModes = 14;
    inline const juce::StringArray springNames   { "1 Spring", "2 Springs", "3 Springs" };
    inline const juce::StringArray gateShapeNames{ "Gate", "Nonlinear", "Reverse" };
    inline const juce::StringArray digiTypeNames { "Hall", "Plate", "Room", "Chorus Space" };
    inline const juce::StringArray vintTypeNames { "Plate", "Chamber", "Hall 70s", "Hall 80s" };
    inline const juce::StringArray roomTypeNames { "Room", "Studio", "Hall", "Church" };
    inline const juce::StringArray irNames       { "Hall", "Large Hall", "Cathedral", "Plate", "Chamber", "Room", "Dark Cloud", "User File" };
    inline const juce::StringArray swellDivNames { "1/8", "1/4", "1/2", "1 bar", "2 bars" };
    // quarter-note multiples for swellDivNames
    inline constexpr double swellDivQuarters[5] = { 0.5, 1.0, 2.0, 4.0, 8.0 };

    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    /** One-line help shown when hovering a control. Empty string if unknown. */
    juce::String getParamHelp (const juce::String& paramID);
}
