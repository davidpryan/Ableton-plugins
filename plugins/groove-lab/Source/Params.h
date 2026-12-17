// Parameter IDs. NEVER rename or renumber after release (breaks saved Live sets).
#pragma once
namespace ids {
// the first eight are the ones Live shows first in Configure mode / Push
inline constexpr const char* mode = "mode";
inline constexpr const char* style = "style";
inline constexpr const char* density = "density";
inline constexpr const char* variation = "variation";
inline constexpr const char* swing = "swing";
inline constexpr const char* hSwing = "hSwing";
inline constexpr const char* morph = "morph";
inline constexpr const char* steps = "steps";

inline constexpr const char* seed = "seed";
inline constexpr const char* rate = "rate";
inline constexpr const char* swingGrid = "swingGrid";
inline constexpr const char* genProb = "genProb";
inline constexpr const char* reroll = "reroll";
inline constexpr const char* slot = "slot";
inline constexpr const char* audition = "audition";
inline constexpr const char* live = "live";
inline constexpr const char* randMode = "randMode";
inline constexpr const char* outChannel = "outChannel";
inline constexpr const char* midiOut = "midiOut";
inline constexpr const char* exportBars = "exportBars";
inline constexpr const char* synthOn = "synthOn";
inline constexpr const char* synthVol = "synthVol";
inline constexpr const char* kit = "kit";

inline constexpr const char* hGrid = "hGrid";
inline constexpr const char* hQuant = "hQuant";
inline constexpr const char* hSpread = "hSpread";
inline constexpr const char* hVelSpread = "hVelSpread";
inline constexpr const char* hVelGroove = "hVelGroove";
inline constexpr const char* hGhost = "hGhost";
inline constexpr const char* hGhostVel = "hGhostVel";
inline constexpr const char* hGhostPos = "hGhostPos";
inline constexpr const char* hLatency = "hLatency";
inline constexpr const char* humGen = "humGen";

// beat school (added in 1.1; appended so 1.0 sessions load unchanged)
inline constexpr const char* genre = "genre";
inline constexpr const char* lesson = "lesson";

// per-lane parameters are "l<lane><suffix>", e.g. "l0Mute", "l3Len"
inline constexpr const char* sMute = "Mute";
inline constexpr const char* sSolo = "Solo";
inline constexpr const char* sLock = "Lock";
inline constexpr const char* sNote = "Note";
inline constexpr const char* sLen = "Len";
inline constexpr const char* sRot = "Rot";
inline constexpr const char* sShift = "Shift";
inline constexpr const char* sLvl = "Lvl";
inline constexpr const char* sDec = "Dec";
inline constexpr const char* sChain = "Chain";
inline constexpr const char* sChainP = "ChainP";

// state property holding the encoded pattern bank (slots A and B)
inline constexpr const char* bankProp = "bank";
}
