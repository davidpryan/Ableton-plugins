// Parameter IDs. NEVER rename after release (breaks saved Live sets).
#pragma once
#include <juce_core/juce_core.h>

namespace ids {
inline constexpr const char* on = "on";
inline constexpr const char* key = "key";
inline constexpr const char* scale = "scale";          // scales in engine order, then Custom
inline constexpr const char* correct = "correct";      // Nearest, Up, Down, Block
inline constexpr const char* chords = "chords";
inline constexpr const char* notes = "notes";
inline constexpr const char* inversion = "inversion";
inline constexpr const char* voicing = "voicing";
inline constexpr const char* octUp = "octUp";
inline constexpr const char* octDown = "octDown";
inline constexpr const char* colour = "colour";
inline constexpr const char* alter = "alter";          // momentary
inline constexpr const char* sus = "sus";              // momentary
inline constexpr const char* reach = "reach";          // momentary
inline constexpr const char* added = "added";          // velocity of added notes
inline constexpr const char* keySwitches = "keySwitches";
inline constexpr const char* channel = "channel";      // 0 = as played
inline constexpr const char* synthOn = "synthOn";
inline constexpr const char* synthVol = "synthVol";
inline constexpr const char* tone = "tone";
inline constexpr const char* release = "release";
inline juce::String custom(int i) { return "custom" + juce::String(i); }   // semitones above the key
}
