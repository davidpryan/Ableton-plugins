// Parameter IDs. NEVER rename or renumber after release (breaks saved Live sets).
#pragma once
namespace ids {
// the first eight are what Live shows first in Configure mode / on Push
inline constexpr const char* wave = "wave";
inline constexpr const char* pitchAmt = "pitchAmt";       // "Punch"
inline constexpr const char* pitchTime = "pitchTime";
inline constexpr const char* decay = "decay";
inline constexpr const char* glide = "glide";
inline constexpr const char* drive = "drive";
inline constexpr const char* tone = "tone";
inline constexpr const char* level = "level";

inline constexpr const char* transpose = "transpose";
inline constexpr const char* fine = "fine";
inline constexpr const char* bendRange = "bendRange";
inline constexpr const char* phaseReset = "phaseReset";
inline constexpr const char* glideMode = "glideMode";
inline constexpr const char* legatoEnv = "legatoEnv";
inline constexpr const char* pitchCurve = "pitchCurve";
inline constexpr const char* attack = "attack";
inline constexpr const char* sustain = "sustain";
inline constexpr const char* release = "release";
inline constexpr const char* click = "click";
inline constexpr const char* clickTone = "clickTone";
inline constexpr const char* harm = "harm";
inline constexpr const char* driveType = "driveType";
inline constexpr const char* driveMix = "driveMix";
inline constexpr const char* hpf = "hpf";
inline constexpr const char* velLevel = "velLevel";
inline constexpr const char* velPunch = "velPunch";

inline constexpr const char* duckTrig = "duckTrig";
inline constexpr const char* duckDepth = "duckDepth";
inline constexpr const char* duckGrid = "duckGrid";
inline constexpr const char* duckSteps = "duckSteps";
inline constexpr const char* duckLen = "duckLen";
inline constexpr const char* duckAttack = "duckAttack";
inline constexpr const char* duckShape = "duckShape";
inline constexpr const char* duckPreview = "duckPreview";
inline constexpr const char* duckMidiCh = "duckMidiCh";
inline constexpr const char* duckMidiNote = "duckMidiNote";
// step switches are "ds0" .. "ds15"
inline constexpr const char* stepPrefix = "ds";

// state property holding the custom duck curve (9 space-separated numbers)
inline constexpr const char* curveProp = "duckCurve";
}
