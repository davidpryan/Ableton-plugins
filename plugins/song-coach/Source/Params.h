// Song Coach parameter IDs. NEVER rename or renumber after release (breaks saved Live sets).
#pragma once
#include <juce_core/juce_core.h>
#include "Engine/Song.h"

namespace ids {
// ---- most important first ----
inline constexpr const char* keyRoot = "keyRoot";
inline constexpr const char* scale = "scale";
inline constexpr const char* tempo = "tempo";
inline constexpr const char* genre = "genre";
inline constexpr const char* complexity = "complexity";
inline constexpr const char* seed = "seed";
inline constexpr const char* run = "run";
inline constexpr const char* syncMode = "sync";
inline constexpr const char* loop = "loop";
inline constexpr const char* followKey = "followKey";
inline constexpr const char* perform = "perform";
inline constexpr const char* kind = "kind";
// ---- feel ----
inline constexpr const char* swing = "swing";
inline constexpr const char* humanize = "humanize";
inline constexpr const char* voiceLead = "voiceLead";
inline constexpr const char* spread = "spread";
inline constexpr const char* contour = "contour";
inline constexpr const char* melSpan = "melSpan";
// ---- output ----
inline constexpr const char* midiOut = "midiOut";
inline constexpr const char* synthOn = "synthOn";
inline constexpr const char* synthVol = "synthVol";

// parts: "<prefix>On", "Style", "Dens", "Var", "Oct", "Vel", "Seed", "Vol"
inline const char* partPrefix(int part) { static const char* p[] = { "ch", "me", "ba", "dr" }; return p[part]; }
inline juce::String part(int part, const char* what) { return juce::String(partPrefix(part)) + what; }
// sections: "k0".."k7" (kind), "b0".."b7" (bars index)
inline juce::String secKind(int i) { return "k" + juce::String(i); }
inline juce::String secBars(int i) { return "b" + juce::String(i); }
// progressions: g = 0 verse, 1 chorus, 2 bridge
inline juce::String progRoot(int g, int i) { return "p" + juce::String(g) + "Root" + juce::String(i); }
inline juce::String progType(int g, int i) { return "p" + juce::String(g) + "Type" + juce::String(i); }
inline juce::String progBeats(int g, int i) { return "p" + juce::String(g) + "Beats" + juce::String(i); }
inline juce::String progLock(int g, int i) { return "p" + juce::String(g) + "Lock" + juce::String(i); }
inline juce::String progLen(int g) { return "p" + juce::String(g) + "Len"; }
}
