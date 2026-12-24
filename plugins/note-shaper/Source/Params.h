// Parameter IDs. NEVER rename after release (breaks saved Live sets).
#pragma once
#include <juce_core/juce_core.h>

namespace ids {
inline constexpr const char* active = "active";
inline constexpr const char* order = "order";             // Sieve>Shape, Shape>Sieve, Shape sieved only
inline constexpr const char* pitchSieve = "pitchSieve";
inline constexpr const char* lowNote = "lowNote";
inline constexpr const char* highNote = "highNote";
inline constexpr const char* pitchInvert = "pitchInvert";
inline constexpr const char* velSieve = "velSieve";
inline constexpr const char* lowVel = "lowVel";
inline constexpr const char* highVel = "highVel";
inline constexpr const char* velInvert = "velInvert";
inline constexpr const char* pitchOn = "pitchOn";
inline constexpr const char* pitchMode = "pitchMode";     // Offset, Fixed
inline constexpr const char* semitones = "semitones";     // -24..24
inline constexpr const char* fixedNote = "fixedNote";
inline constexpr const char* octaveOn = "octaveOn";
inline constexpr const char* octave = "octave";           // -3..3
inline constexpr const char* velOn = "velOn";
inline constexpr const char* velMode = "velMode";         // Offset, Fixed, Scale
inline constexpr const char* velOffset = "velOffset";
inline constexpr const char* velFixed = "velFixed";
inline constexpr const char* velScale = "velScale";       // 1..800 %
inline constexpr const char* velFloor = "velFloor";
inline constexpr const char* velCeiling = "velCeiling";
inline juce::String curve(int i) { return "curve" + juce::String(i + 1); }
inline constexpr const char* lengthOn = "lengthOn";
inline constexpr const char* lengthMode = "lengthMode";   // Min, Max, Fixed
inline constexpr const char* length = "length";           // synced division
inline constexpr const char* polyOn = "polyOn";
inline constexpr const char* voices = "voices";           // 1..16
inline constexpr const char* priority = "priority";       // First, Low, High, Last
inline constexpr const char* holdOn = "holdOn";
inline constexpr const char* holdMode = "holdMode";       // All, Latch, Chord
inline constexpr const char* nudgeOn = "nudgeOn";
inline constexpr const char* nudgeMs = "nudgeMs";         // 0..500
// routing and monitoring: presets never touch these
inline constexpr const char* outChannel = "outChannel";   // 1..16
inline constexpr const char* spillChannel = "spillChannel"; // 0 = off, 1..16
inline constexpr const char* synthOn = "synthOn";
inline constexpr const char* synthVol = "synthVol";
inline constexpr const char* synthWave = "synthWave";
inline constexpr const char* synthTone = "synthTone";
inline constexpr const char* synthDecay = "synthDecay";
}

namespace lengths {
inline constexpr int kNum = 14, kDefault = 5;
inline const char* const names[kNum] = { "Pulse", "1/128", "1/64", "1/32", "1/16T", "1/16", "1/8T", "1/16.", "1/8", "1/8.", "1/4", "1/2", "3/4", "1/1" };
// in quarter notes
inline constexpr double beats[kNum] = { 1.0 / 240.0, 0.03125, 0.0625, 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.375, 0.5, 0.75, 1.0, 2.0, 3.0, 4.0 };
}
