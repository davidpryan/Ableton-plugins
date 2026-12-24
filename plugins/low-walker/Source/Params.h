// Parameter IDs. These must never change after release.
#pragma once
#include <juce_core/juce_core.h>

namespace ids {
// global
inline constexpr const char* slot = "slot";
inline constexpr const char* mode = "mode";
inline constexpr const char* followPitch = "followPitch";
inline constexpr const char* followVel = "followVel";
inline constexpr const char* matchChord = "matchChord";
inline constexpr const char* followOct = "followOct";
inline constexpr const char* octave = "octave";
inline constexpr const char* velAdjust = "velAdjust";
inline constexpr const char* lenAdjust = "lenAdjust";
inline constexpr const char* outChannel = "outChannel";
inline constexpr const char* midiOut = "midiOut";
inline constexpr const char* synthOn = "synthOn";
inline constexpr const char* synthVol = "synthVol";
inline constexpr const char* synthTone = "synthTone";

// per pattern: slotId (index 0..7, name)
inline constexpr const char* perSlot[] = {
    "root", "steps", "rate", "shuffle", "shift", "onBank", "offBank", "onGroove", "offGroove", "onVel", "offVel",
    "onLen", "offLen", "shape", "onVary", "offVary", "range", "minor", "line", "movement", "slide", "accent" };
inline constexpr int numPerSlot = 22;
enum Field { Root, Steps, Rate, Shuffle, Shift, OnBank, OffBank, OnGroove, OffGroove, OnVel, OffVel,
             OnLen, OffLen, Shape, OnVary, OffVary, Range, Minor, Line, Movement, Slide, Accent };

inline juce::String slotId (int slotIndex, int field) { return "p" + juce::String (slotIndex + 1) + "_" + perSlot[field]; }
}
