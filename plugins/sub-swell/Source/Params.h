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

// 808 glide sequencer (added in 1.1). Per-step ids are "sqo0".."sqo15" (on), "sqn0".. (note), "sqs0".. (slide), "sqa0".. (accent)
inline constexpr const char* seqOn = "seqOn";
inline constexpr const char* seqGrid = "seqGrid";
inline constexpr const char* seqSteps = "seqSteps";
inline constexpr const char* seqGate = "seqGate";
inline constexpr const char* seqSlide = "seqSlide";
inline constexpr const char* seqAccent = "seqAccent";
inline constexpr const char* seqPreview = "seqPreview";
inline constexpr const char* seqOnPrefix = "sqo";
inline constexpr const char* seqNotePrefix = "sqn";
inline constexpr const char* seqSlidePrefix = "sqs";
inline constexpr const char* seqAccPrefix = "sqa";

// state property holding the custom duck curve (9 space-separated numbers)
inline constexpr const char* curveProp = "duckCurve";
}
