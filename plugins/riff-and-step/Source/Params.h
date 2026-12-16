// Parameter IDs. NEVER rename or renumber after release (breaks saved Live sets).
#pragma once
namespace ids {
// --- playback (first eight = host automation slots 1-8)
inline constexpr const char* rate = "rate";               // choice 1/4 1/8 1/16 1/32
inline constexpr const char* feel = "feel";               // choice straight/triplet/dotted
inline constexpr const char* swing = "swing";             // 0..0.75
inline constexpr const char* gate = "gate";               // 0.1..2
inline constexpr const char* scale = "scale";             // choice (rs::scaleName)
inline constexpr const char* root = "root";               // choice C..B
inline constexpr const char* octave = "octave";           // int -3..3
inline constexpr const char* transpose = "transpose";     // int -24..24
inline constexpr const char* chance = "chance";           // 0..1 global probability multiplier
inline constexpr const char* humVel = "humVel";           // 0..1
inline constexpr const char* humTime = "humTime";         // 0..1
inline constexpr const char* seed = "seed";               // int 1..9999
inline constexpr const char* ccANumber = "ccANumber";     // int 0..127
inline constexpr const char* ccBNumber = "ccBNumber";     // int 0..127
inline constexpr const char* ccAOn = "ccAOn";             // bool
inline constexpr const char* ccBOn = "ccBOn";             // bool
// --- triggering / output
inline constexpr const char* triggerMode = "triggerMode"; // choice: Always, While held, Latch
inline constexpr const char* followMidi = "followMidi";   // bool: transpose by played note relative to baseNote
inline constexpr const char* baseNote = "baseNote";       // int 0..127 (default 60 = no transpose)
inline constexpr const char* restart = "restart";         // bool: restart pattern on each new note-on
inline constexpr const char* outChannel = "outChannel";   // int 1..16
inline constexpr const char* midiOut = "midiOut";         // bool
inline constexpr const char* exportBars = "exportBars";   // int 1..64
// --- riff generator
inline constexpr const char* riffStyle = "riffStyle";     // choice rs::riffStyleName
inline constexpr const char* riffLength = "riffLength";   // int 1..32
inline constexpr const char* riffDensity = "riffDensity";
inline constexpr const char* riffRepeat = "riffRepeat";
inline constexpr const char* riffLeap = "riffLeap";
inline constexpr const char* riffContour = "riffContour"; // -1..1
inline constexpr const char* riffLow = "riffLow";         // int -14..0 (degrees)
inline constexpr const char* riffHigh = "riffHigh";       // int 0..14 (degrees)
inline constexpr const char* riffOctave = "riffOctave";   // 0..1 octave jump chance
inline constexpr const char* riffAccent = "riffAccent";
inline constexpr const char* riffVelVar = "riffVelVar";
inline constexpr const char* riffVel = "riffVel";         // int 1..127
inline constexpr const char* riffLenVar = "riffLenVar";
inline constexpr const char* riffSlide = "riffSlide";
inline constexpr const char* riffTie = "riffTie";
inline constexpr const char* riffRatchet = "riffRatchet";
inline constexpr const char* riffChanceVar = "riffChanceVar";
inline constexpr const char* riffDownbeat = "riffDownbeat"; // bool
inline constexpr const char* euclidPulses = "euclidPulses"; // int 0..32
inline constexpr const char* euclidRot = "euclidRot";       // int 0..31
// --- preview synth
inline constexpr const char* synthOn = "synthOn";         // bool
inline constexpr const char* synthVol = "synthVol";       // 0..1
inline constexpr const char* synthWave = "synthWave";     // choice Saw, Square, Pulse, Triangle
inline constexpr const char* synthCutoff = "synthCutoff"; // 0..1
inline constexpr const char* synthRes = "synthRes";       // 0..1
inline constexpr const char* synthEnv = "synthEnv";       // 0..1 filter envelope amount
inline constexpr const char* synthDecay = "synthDecay";   // 0..1
inline constexpr const char* synthGlide = "synthGlide";   // 0..1 slide glide time
}
