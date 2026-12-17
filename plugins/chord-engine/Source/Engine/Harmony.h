// Chord Engine - voice-leading analysis, reharmonization and gospel / future-bass voicing modes (JUCE-free, unit tested).
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "Theory.h"

namespace ce {

// ---------------------------------------------------------------------------------------------
// Voice leading analysis between two voiced chords (ascending MIDI notes).
struct VoiceMotion { int from = -1, to = -1; };       // from/to == -1 when the voice starts or ends here
struct VLReport {
    std::vector<VoiceMotion> voices;       // matched voices, ordered low to high by their new pitch
    int totalMotion = 0;                   // sum of |semitone movement| over matched voices
    int commonTones = 0;                   // matched voices that do not move
    int maxLeap = 0;
    bool parallelFifths = false, parallelOctaves = false;
};
VLReport analyzeVoiceLeading(const std::vector<int>& prev, const std::vector<int>& next);

// ---------------------------------------------------------------------------------------------
// Voicing modes (saved in the `voiceMode` parameter: only append)
enum VoiceMode { VmOff = 0, VmGospel, VmFutureBass, kNumVoiceModes };
const char* voiceModeName(int);
const char* voiceModeBlurb(int);
// Voices the chord (intervals relative to its root) for the mode. Returns ascending notes; the first `nBass` are
// the bass / sub notes, the rest the upper structure. VmOff returns an empty vector.
std::vector<int> modeVoicing(int mode, const std::vector<int>& intervals, int rootNote, int& nBass);
// Shift the upper structure (notes after nBass) by whole octaves so it sits as close as possible to `prevUpper`.
std::vector<int> fitUpperToPrevious(std::vector<int> notes, int nBass, const std::vector<int>& prevUpper);

// ---------------------------------------------------------------------------------------------
// Reharmonization
struct ReharmOption { std::string name; int rootOffset = 0; int type = 0; };
// Substitutions for the chord at rootOffset (semitones above the key root). nextRootOffset < 0 when unknown.
std::vector<ReharmOption> reharmonize(int rootOffset, int type, int nextRootOffset, bool minorKey);
// Replaces a share (`amount` 0..1) of the unlocked slots in [0,length) with a deterministic pick from `seed`.
// Returns the number of slots changed.
int reharmonizeProgression(std::array<ProgSlot, kMaxProgSlots>& slots, int length, bool minorKey, float amount, uint32_t seed);

} // namespace ce
