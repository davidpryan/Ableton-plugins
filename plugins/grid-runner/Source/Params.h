// Parameter IDs. NEVER rename after release (breaks saved Live sets).
#pragma once

namespace ids {
inline constexpr const char* pattern = "pattern";       // choice A1..D8
inline constexpr const char* transpose = "transpose";
inline constexpr const char* gate = "gate";
inline constexpr const char* swing = "swing";
inline constexpr const char* accent = "accent";
inline constexpr const char* mute = "mute";
inline constexpr const char* root = "root";
inline constexpr const char* scale = "scale";
inline constexpr const char* switchMode = "switchMode";
inline constexpr const char* trigger = "trigger";       // Host, Free run, While held, Latch
inline constexpr const char* followKeys = "followKeys";
inline constexpr const char* keySelect = "keySelect";   // notes 0..31 pick patterns
inline constexpr const char* curveOn = "curveOn";
inline constexpr const char* cc = "cc";
inline constexpr const char* channel = "channel";
inline constexpr const char* synthOn = "synthOn";
inline constexpr const char* synthVol = "synthVol";
inline constexpr const char* tone = "tone";
inline constexpr const char* release = "release";
}
