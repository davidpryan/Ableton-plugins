// Parameter IDs. NEVER rename after release (breaks saved Live sets).
#pragma once
#include <string>

namespace ids {
inline constexpr const char* playMode = "playMode";     // Song, Free run, Keys held, Keys latch
inline constexpr const char* base = "base";
inline constexpr const char* globalSteps = "globalSteps";
inline constexpr const char* masterVary = "masterVary";
inline constexpr const char* variation = "variation";
inline constexpr const char* evolve = "evolve";
inline constexpr const char* toScale = "toScale";
inline constexpr const char* key = "key";               // Base, C..B
inline constexpr const char* scale = "scale";
inline constexpr const char* octave = "octave";
inline constexpr const char* output = "output";
inline constexpr const char* channel = "channel";
inline constexpr const char* split = "split";
inline constexpr const char* mute = "mute";
inline constexpr const char* freezeStart = "freezeStart";
inline constexpr const char* freezeLen = "freezeLen";
inline constexpr const char* synthOn = "synthOn";
inline constexpr const char* synthVol = "synthVol";
inline constexpr const char* tone = "tone";

// per line: "l1_steps" .. "l4_freeze"
enum LineParam { On, Steps, Rate, Shift, Density, PatVary, Bias, Length, LenVary, Velocity, VelVary,
                 PitchVary, Spread, High, Low, Offset, Freeze, kNumLineParams };
inline std::string line(int index, int param) {
    static const char* const n[kNumLineParams] = { "on", "steps", "rate", "shift", "density", "patVary", "bias", "length",
        "lenVary", "velocity", "velVary", "pitchVary", "spread", "high", "low", "offset", "freeze" };
    return "l" + std::to_string(index + 1) + "_" + n[param];
}
}
