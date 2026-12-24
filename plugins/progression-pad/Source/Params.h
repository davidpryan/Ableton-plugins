// Parameter IDs. NEVER rename after release (breaks saved Live sets).
#pragma once

namespace ids {
inline constexpr const char* pattern = "pattern";      // choice 1..8
inline constexpr const char* switchMode = "switchMode";
inline constexpr const char* chord = "chord";          // selected pad 1..16 (automatable chord select)
inline constexpr const char* trig = "trig";            // automatable gate: sounds the selected chord
inline constexpr const char* run = "run";              // play the timeline
inline constexpr const char* sync = "sync";            // Host, Free run
inline constexpr const char* octave = "octave";
inline constexpr const char* velocity = "velocity";    // global velocity offset
inline constexpr const char* midiTrig = "midiTrig";    // incoming notes play pads
inline constexpr const char* extOnly = "extOnly";      // pad notes only select; B keys play
inline constexpr const char* velSens = "velSens";      // scale by incoming velocity
inline constexpr const char* channel = "channel";
inline constexpr const char* rootOut = "rootOut";      // also send the chord root on its own channel
inline constexpr const char* rootChannel = "rootChannel";
inline constexpr const char* rootOctave = "rootOctave";
inline constexpr const char* synthOn = "synthOn";
inline constexpr const char* synthVol = "synthVol";
inline constexpr const char* tone = "tone";
inline constexpr const char* release = "release";
}
