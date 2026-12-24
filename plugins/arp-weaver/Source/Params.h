// Parameter IDs. NEVER rename after release (breaks saved Live sets).
#pragma once
#include <juce_core/juce_core.h>

namespace ids {
inline constexpr const char* arpOn = "arpOn";
inline constexpr const char* hold = "hold";               // Off, Add, Replace, While Held, Toggle
inline constexpr const char* playMode = "playMode";       // Restart, Follow Song
inline constexpr const char* rate = "rate";
inline constexpr const char* steps = "steps";             // 4..64
inline constexpr const char* shuffle = "shuffle";         // 50..75 %
inline constexpr const char* humanize = "humanize";

inline constexpr const char* warpOn = "warpOn";
inline constexpr const char* warpPattern = "warpPattern"; // 0..63
inline constexpr const char* warpLength = "warpLength";   // 0.1..4, above = Hold
inline constexpr const char* warpVelMode = "warpVelMode"; // Offset, Fixed
inline constexpr const char* warpVelOffset = "warpVelOffset";
inline constexpr const char* warpVel = "warpVel";
inline constexpr const char* warpOct = "warpOct";         // -2..2

inline constexpr const char* weftOn = "weftOn";
inline constexpr const char* shape = "shape";             // 40 shapes
inline constexpr const char* density = "density";
inline constexpr const char* shift = "shift";             // -16..16
inline constexpr const char* weftLength = "weftLength";
inline constexpr const char* weftVelMode = "weftVelMode";
inline constexpr const char* weftVelOffset = "weftVelOffset";
inline constexpr const char* weftVel = "weftVel";
inline constexpr const char* weftOct = "weftOct";

inline constexpr const char* ratchetType = "ratchetType";
inline constexpr const char* ratchetAmount = "ratchetAmount";
inline constexpr const char* ratchetWeftOnly = "ratchetWeftOnly";
inline constexpr const char* ratchetSeed = "ratchetSeed";
inline constexpr const char* jumpType = "jumpType";
inline constexpr const char* jumpAmount = "jumpAmount";
inline constexpr const char* jumpWeftOnly = "jumpWeftOnly";
inline constexpr const char* jumpSeed = "jumpSeed";
// routing and monitoring: presets never touch these
inline constexpr const char* midiOut = "midiOut";
inline constexpr const char* warpChannel = "warpChannel"; // 1..16
inline constexpr const char* weftChannel = "weftChannel"; // 1..16
inline constexpr const char* exportBars = "exportBars";   // 1..16
inline constexpr const char* synthOn = "synthOn";
inline constexpr const char* synthVol = "synthVol";
inline constexpr const char* synthWave = "synthWave";     // Saw, Square, Triangle
inline constexpr const char* synthTone = "synthTone";
inline constexpr const char* synthDecay = "synthDecay";
}

namespace rates {
inline constexpr int kNum = 11, kDefault = 7;
inline const char* const names[kNum] = { "1/1", "1/2", "1/4", "3/16", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64" };
// length of one step in quarter notes
inline constexpr double beats[kNum] = { 4.0, 2.0, 1.0, 0.75, 2.0 / 3.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 0.0625 };
}
