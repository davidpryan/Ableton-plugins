// Parameter IDs. NEVER rename after release (breaks saved Live sets).
#pragma once
#include <juce_core/juce_core.h>
#include <cstdint>

namespace ids {
inline constexpr const char* diceOn = "diceOn";
inline constexpr const char* repeatMode = "repeatMode";   // Free, Song Position, Note Order
inline constexpr const char* seed = "seed";               // 1..9999
inline constexpr const char* syncChance = "syncChance";
inline constexpr const char* chordAsOne = "chordAsOne";
inline constexpr const char* key = "key";
inline constexpr const char* scale = "scale";
inline constexpr const char* snapAll = "snapAll";
inline constexpr const char* playChance = "playChance";
inline constexpr const char* condOn = "condOn";
inline constexpr const char* condLength = "condLength";   // 2..8
inline constexpr const char* condReset = "condReset";
inline juce::String cond(int i) { return "cond" + juce::String(i + 1); }
inline constexpr const char* pitchChance = "pitchChance";
inline constexpr const char* pitchMode = "pitchMode";
inline constexpr const char* pitchRange = "pitchRange";
inline constexpr const char* pitchLow = "pitchLow";
inline constexpr const char* pitchHigh = "pitchHigh";
inline constexpr const char* pitchNote = "pitchNote";
inline constexpr const char* octaveChance = "octaveChance";
inline constexpr const char* octaveDir = "octaveDir";
inline constexpr const char* octaveRange = "octaveRange";
inline constexpr const char* velChance = "velChance";
inline constexpr const char* velMode = "velMode";
inline constexpr const char* velRange = "velRange";
inline constexpr const char* velLow = "velLow";
inline constexpr const char* velHigh = "velHigh";
inline constexpr const char* velValue = "velValue";
inline constexpr const char* timeChance = "timeChance";
inline constexpr const char* timeMs = "timeMs";
inline constexpr const char* lenChance = "lenChance";
inline constexpr const char* lenMode = "lenMode";
inline constexpr const char* lenA = "lenA";
inline constexpr const char* lenB = "lenB";
// routing and monitoring: presets never touch these
inline constexpr const char* midiOut = "midiOut";
inline constexpr const char* outChannel = "outChannel";       // 0 = as input
inline constexpr const char* rejectChannel = "rejectChannel"; // 0 = drop
inline constexpr const char* exportBars = "exportBars";
inline constexpr const char* synthOn = "synthOn";
inline constexpr const char* synthVol = "synthVol";
inline constexpr const char* synthWave = "synthWave";
inline constexpr const char* synthTone = "synthTone";
inline constexpr const char* synthDecay = "synthDecay";
}

namespace tables {
inline constexpr int kScales = 14;
inline const char* const scaleNames[kScales] = { "Chromatic", "Major", "Minor", "Dorian", "Phrygian", "Lydian", "Mixolydian",
    "Locrian", "Harmonic Minor", "Melodic Minor", "Major Pentatonic", "Minor Pentatonic", "Blues", "Whole Tone" };
// bit n = n semitones above the key
inline constexpr uint16_t scaleMasks[kScales] = { 0xFFF, 0xAB5, 0x5AD, 0x6AD, 0x5AB, 0xAD5, 0x6B5, 0x56B, 0x9AD, 0xAAD,
    0x295, 0x4A9, 0x4E9, 0x555 };
inline const char* const keyNames[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
inline constexpr int kLengths = 12;
inline const char* const lengthNames[kLengths] = { "1/64", "1/32", "1/16T", "1/16", "1/8T", "1/8", "1/8.", "1/4", "1/4.", "1/2", "1 bar", "2 bars" };
inline constexpr double lengthBeats[kLengths] = { 0.0625, 0.125, 1.0 / 6.0, 0.25, 1.0 / 3.0, 0.5, 0.75, 1.0, 1.5, 2.0, 4.0, 8.0 };
}
