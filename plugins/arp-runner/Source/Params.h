// Parameter IDs. NEVER rename after release (breaks saved Live sets).
#pragma once
#include <juce_core/juce_core.h>

namespace ids {
inline constexpr const char* arpOn = "arpOn";
inline constexpr const char* mode = "mode";               // Up, Down, Up+Down, Random, As played
inline constexpr const char* insert = "insert";           // Off, Low, High, 3-1, 4-2
inline constexpr const char* octaves = "octaves";         // 1..4
inline constexpr const char* octShift = "octShift";       // -3..3
inline constexpr const char* hold = "hold";
inline constexpr const char* gate = "gate";               // 0.05..1 (1 = tie)
inline constexpr const char* shuffle = "shuffle";         // 0..1
inline constexpr const char* sync = "sync";
inline constexpr const char* rate = "rate";               // synced division
inline constexpr const char* freeHz = "freeHz";           // 0.1..250
inline constexpr const char* velMode = "velMode";         // As played, Fixed
inline constexpr const char* velocity = "velocity";       // 1..127
inline constexpr const char* accent = "accent";           // 0..64
inline constexpr const char* repeatSingle = "repeatSingle";
inline constexpr const char* rests = "rests";             // Wait, Skip
inline constexpr const char* patLen = "patLen";           // 1..16
inline juce::String step(int i) { return "step" + juce::String(i + 1); }   // Rest, On, Accent
// routing and monitoring: presets never touch these
inline constexpr const char* midiOut = "midiOut";
inline constexpr const char* outChannel = "outChannel";   // 1..16
inline constexpr const char* exportBars = "exportBars";   // 1..16
inline constexpr const char* synthOn = "synthOn";
inline constexpr const char* synthVol = "synthVol";
inline constexpr const char* synthWave = "synthWave";     // Saw, Square, Triangle
inline constexpr const char* synthTone = "synthTone";
inline constexpr const char* synthDecay = "synthDecay";
}

namespace rates {
inline constexpr int kNum = 13, kDefault = 7;
inline const char* const names[kNum] = { "1/2", "1/4", "1/4T", "1/8.", "1/8", "1/8T", "1/16.", "1/16", "1/16T", "1/32", "1/32T", "1/64", "1/128" };
// length of one step in quarter notes
inline constexpr double beats[kNum] = { 2.0, 1.0, 2.0 / 3.0, 0.75, 0.5, 1.0 / 3.0, 0.375, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625, 0.03125 };
}
