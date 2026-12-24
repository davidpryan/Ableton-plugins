// Parameter IDs. NEVER rename after release (breaks saved Live sets).
#pragma once
#include <juce_core/juce_core.h>

namespace ids {
// Per arpeggiator: prefix "a_" or "b_", see arp().
inline juce::String arp(int a, const char* name) { return juce::String(a == 0 ? "a_" : "b_") + name; }
inline constexpr const char* on = "on";
inline constexpr const char* low = "low";                 // input range, MIDI notes
inline constexpr const char* high = "high";
inline constexpr const char* rate = "rate";
inline constexpr const char* direction = "dir";           // Up, Down, Up+Down, Random, As Played
inline constexpr const char* octaves = "octaves";         // 1..4
inline constexpr const char* repeat = "repeat";
inline constexpr const char* hold = "hold";
inline constexpr const char* stepsOn = "stepsOn";
inline constexpr const char* steps = "steps";             // 1..16
inline constexpr const char* patternOn = "patternOn";
inline constexpr const char* velocityOn = "velocityOn";
inline constexpr const char* shift = "shift";             // -16..16
inline constexpr const char* transpose = "transpose";     // -24..24
inline constexpr const char* gate = "gate";               // 0.25..4 steps
inline constexpr const char* shuffle = "shuffle";         // 0..1
inline juce::String velocity(int a, int i) { return arp(a, "vel") + juce::String(i + 1); }   // 0..127
inline juce::String cells(int a, int i) { return arp(a, "pat") + juce::String(i + 1); }      // 4 rows x 2 bits
// routing and monitoring: presets never touch these
inline constexpr const char* channel = "channel";         // per arpeggiator, 1..16
inline constexpr const char* midiOut = "midiOut";
inline constexpr const char* exportBars = "exportBars";   // 1..16
inline constexpr const char* synthOn = "synthOn";
inline constexpr const char* synthVol = "synthVol";
inline constexpr const char* synthTone = "synthTone";
inline constexpr const char* synthDecay = "synthDecay";
}

namespace rates {
inline constexpr int kNum = 21, kDefault = 16;
inline const char* const names[kNum] = { "8 Bars", "4 Bars", "3 Bars", "2 Bars", "7/4", "6/4", "5/4", "1 Bar", "3/4", "1/2",
                                         "3/8", "1/4", "3/16", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64" };
// length of one step in quarter notes
inline constexpr double beats[kNum] = { 32.0, 16.0, 12.0, 8.0, 7.0, 6.0, 5.0, 4.0, 3.0, 2.0,
                                        1.5, 1.0, 0.75, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625 };
}
