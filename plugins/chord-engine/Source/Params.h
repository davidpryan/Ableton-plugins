// Parameter IDs. NEVER rename or renumber after release (breaks saved Live sets).
#pragma once
namespace ids {
// ---- most important first (host automation lists show these first) ----
inline constexpr const char* source = "source";
inline constexpr const char* style = "style";
inline constexpr const char* keyRoot = "keyRoot";
inline constexpr const char* scale = "scale";
inline constexpr const char* chordKind = "chordKind";
inline constexpr const char* inversion = "inversion";
inline constexpr const char* spread = "spread";
inline constexpr const char* octave = "octave";
// ---- chords / voicing ----
inline constexpr const char* chordOct = "chordOct";
inline constexpr const char* bass = "bass";
inline constexpr const char* voiceLead = "voiceLead";
inline constexpr const char* fixedVel = "fixedVel";
inline constexpr const char* velFixed = "velFixed";
inline constexpr const char* humVel = "humVel";
inline constexpr const char* humTime = "humTime";
// ---- strum ----
inline constexpr const char* strumMs = "strumMs";
inline constexpr const char* strumDir = "strumDir";
inline constexpr const char* strumCurve = "strumCurve";
// ---- triggering ----
inline constexpr const char* trigLow = "trigLow";
inline constexpr const char* trigHigh = "trigHigh";
inline constexpr const char* passThru = "passThru";
inline constexpr const char* scaleLock = "scaleLock";
inline constexpr const char* hold = "hold";
inline constexpr const char* ksOn = "ksOn";
inline constexpr const char* ksBase = "ksBase";
inline constexpr const char* mapWrap = "mapWrap";
inline constexpr const char* mapWrapBase = "mapWrapBase";
// ---- arp ----
inline constexpr const char* arpPattern = "arpPattern";
inline constexpr const char* arpRate = "arpRate";
inline constexpr const char* arpFeel = "arpFeel";
inline constexpr const char* arpOctaves = "arpOctaves";
inline constexpr const char* arpLen = "arpLen";
inline constexpr const char* arpGate = "arpGate";
inline constexpr const char* arpSwing = "arpSwing";
inline constexpr const char* arpHum = "arpHum";
inline constexpr const char* arpRetrig = "arpRetrig";
// lanes: "aOn0".."aOn15", "aOct", "aIdx", "aVel", "aGate"
// ---- groove ----
inline constexpr const char* gvRate = "gvRate";
inline constexpr const char* gvFeel = "gvFeel";
inline constexpr const char* gvLen = "gvLen";
inline constexpr const char* gvGate = "gvGate";
inline constexpr const char* gvSwing = "gvSwing";
// lanes: "gOn0".., "gVel", "gLen"
// ---- progression ----
inline constexpr const char* progMode = "progMode";
inline constexpr const char* progLen = "progLen";
inline constexpr const char* audition = "audition";
inline constexpr const char* seed = "seed";
inline constexpr const char* genGenre = "genGenre";
inline constexpr const char* genComplexity = "genComplexity";
inline constexpr const char* genBeats = "genBeats";
// slots: "pRoot0".."pRoot7", "pType", "pBeats", "pInv", "pLock"
// ---- output / synth ----
inline constexpr const char* outChannel = "outChannel";
inline constexpr const char* midiOut = "midiOut";
inline constexpr const char* exportBars = "exportBars";
inline constexpr const char* synthOn = "synthOn";
inline constexpr const char* synthVol = "synthVol";
inline constexpr const char* synthWave = "synthWave";
inline constexpr const char* synthCutoff = "synthCutoff";
inline constexpr const char* synthAttack = "synthAttack";
inline constexpr const char* synthRelease = "synthRelease";
// ---- 1.1 ----
inline constexpr const char* voiceMode = "voiceMode";
}
