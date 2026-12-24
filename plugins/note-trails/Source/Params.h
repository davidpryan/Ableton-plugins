// Parameter IDs. NEVER rename after release (breaks saved Live sets).
#pragma once
#include <juce_core/juce_core.h>

namespace ids {
inline constexpr const char* echoOn = "echoOn";
inline constexpr const char* sync = "sync";
inline constexpr const char* rate = "rate";               // synced delay
inline constexpr const char* freeMs = "freeMs";           // 0..1000
inline constexpr const char* repeats = "repeats";         // 0..16
inline constexpr const char* velocity = "velocity";       // 10..200 % per repeat
inline constexpr const char* curve = "curve";             // Even steps, Compound
inline constexpr const char* pitch = "pitch";             // -12..12 semitones per repeat
inline constexpr const char* scale = "scale";
inline constexpr const char* root = "root";
inline constexpr const char* lengthMode = "lengthMode";   // As played, Fixed
inline constexpr const char* gate = "gate";               // fixed length, fraction of the delay
inline juce::String step(int i) { return "play" + juce::String(i); }   // 0 = played note, 1..16 = repeats
// routing and monitoring: presets never touch these (nor the root note)
inline constexpr const char* midiOut = "midiOut";
inline constexpr const char* outChannel = "outChannel";   // 1..16
inline constexpr const char* synthOn = "synthOn";
inline constexpr const char* synthVol = "synthVol";
inline constexpr const char* synthWave = "synthWave";     // Saw, Square, Triangle
inline constexpr const char* synthTone = "synthTone";
inline constexpr const char* synthDecay = "synthDecay";
}

namespace rates {
inline constexpr int kNum = 14, kDefault = 4;
inline const char* const names[kNum] = { "1/2", "1/4.", "1/4", "1/4T", "1/8.", "1/8", "1/8T", "1/16.", "1/16", "1/16T", "1/32", "1/32T", "1/64", "1/128" };
// length in quarter notes
inline constexpr double beats[kNum] = { 2.0, 1.5, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.375, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625, 0.03125 };
}

namespace scales {
inline const char* const names[] = { "Off", "Major", "Minor", "Harmonic Minor", "Dorian", "Mixolydian", "Major Pentatonic", "Minor Pentatonic", "Blues" };
inline const char* const roots[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
}
