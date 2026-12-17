// Parameter IDs. NEVER rename or renumber after release (breaks saved Live sets).
#pragma once
#include <juce_core/juce_core.h>
#include "Engine/DriftEngine.h"

namespace ids {
// --- global (the first eight created parameters are host automation slots 1-8: density 1-4, scale, root, chance, transpose)
inline constexpr const char* scale = "scale";             // choice (dg::scaleName)
inline constexpr const char* root = "root";               // choice C..B
inline constexpr const char* chance = "chance";           // 0..1 global probability multiplier
inline constexpr const char* transpose = "transpose";     // int -24..24
inline constexpr const char* seed = "seed";               // int 1..9999
inline constexpr const char* humVel = "humVel";           // 0..1
inline constexpr const char* humTime = "humTime";         // 0..1
// --- triggering / output
inline constexpr const char* triggerMode = "triggerMode"; // choice: Host, Free run, While held, Latch
inline constexpr const char* followMidi = "followMidi";   // bool: transpose by played note relative to baseNote
inline constexpr const char* baseNote = "baseNote";       // int 0..127 (default 60 = no transpose)
inline constexpr const char* midiOut = "midiOut";         // bool
inline constexpr const char* exportBars = "exportBars";   // int 1..64
// --- preview synth
inline constexpr const char* synthOn = "synthOn";         // bool
inline constexpr const char* synthVol = "synthVol";       // 0..1
inline constexpr const char* synthWave = "synthWave";     // choice Sine, Triangle, Soft saw, Pad
inline constexpr const char* synthAttack = "synthAttack"; // 0..1
inline constexpr const char* synthRelease = "synthRelease"; // 0..1
inline constexpr const char* synthCutoff = "synthCutoff"; // 0..1
inline constexpr const char* synthSpace = "synthSpace";   // 0..1 reverb mix

// --- per loop: id = "l<1..4>_<key>"
namespace key {
inline constexpr const char* on = "on";           // bool
inline constexpr const char* len = "len";         // int 1..64
inline constexpr const char* rate = "rate";       // choice dg::rateName
inline constexpr const char* oct = "oct";         // int -3..3
inline constexpr const char* dens = "dens";       // 0..1
inline constexpr const char* shape = "shape";     // choice dg::shapeName
inline constexpr const char* depth = "depth";     // 0..1
inline constexpr const char* eucP = "eucP";       // int 0..64
inline constexpr const char* eucR = "eucR";       // int 0..63
inline constexpr const char* eucMix = "eucMix";   // 0..1
inline constexpr const char* noteLen = "noteLen"; // 0.1..16 steps
inline constexpr const char* vel = "vel";         // int 1..127
inline constexpr const char* velVar = "velVar";   // 0..1
inline constexpr const char* drift = "drift";     // 0..1
inline constexpr const char* low = "low";         // int -14..0 (degrees)
inline constexpr const char* high = "high";       // int 0..14 (degrees)
inline constexpr const char* chord = "chord";     // 0..1
inline constexpr const char* phase = "phase";     // int 0..63
inline constexpr const char* chan = "chan";       // int 1..16
}
inline constexpr int kNumKeys = 19;
inline constexpr const char* kKeys[kNumKeys] = { key::on, key::len, key::rate, key::oct, key::dens, key::shape, key::depth,
    key::eucP, key::eucR, key::eucMix, key::noteLen, key::vel, key::velVar, key::drift, key::low, key::high, key::chord,
    key::phase, key::chan };
enum KeyIndex { kOn, kLen, kRate, kOct, kDens, kShape, kDepth, kEucP, kEucR, kEucMix, kNoteLen, kVel, kVelVar, kDrift,
                kLow, kHigh, kChord, kPhase, kChan };

inline juce::String loopId(int loop, const char* k) { return "l" + juce::String(loop + 1) + "_" + k; }
}

namespace dg {
// Factory defaults for each loop (also the Init preset): different lengths so the loops drift apart.
inline LoopSettings defaultLoop(int i) {
    LoopSettings l;
    static const int lens[4] = { 5, 7, 11, 13 };
    static const int rates[4] = { 2, 2, 3, 3 };
    static const int octs[4] = { 0, 0, -1, 1 };
    static const float dens[4] = { 0.7f, 0.5f, 0.4f, 0.3f };
    static const float noteLens[4] = { 3.f, 4.f, 2.f, 2.f };
    l.on = true; l.length = lens[i]; l.rate = rates[i]; l.octave = octs[i]; l.density = dens[i]; l.shape = 0; l.depth = 0.4f;
    l.euclidPulses = 0; l.euclidRot = 0; l.euclidMix = 0.5f; l.noteLen = noteLens[i]; l.velocity = 78; l.velVar = 0.3f;
    l.drift = 0.25f; l.low = -2; l.high = 7; l.chordBias = 0.6f; l.phase = 0; l.channel = 1;
    return l;
}
}
