// Song Coach - song generator (JUCE-free). Turns settings (key, scale, arrangement, three progressions and
// four part generators) into a list of notes in beats. Everything is deterministic for a given seed.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>
#include "Theory.h"

namespace sc {

enum PartId { PartChords = 0, PartMelody = 1, PartBass = 2, PartDrums = 3, NumParts = 4 };
constexpr int kSections = 8;
constexpr int kProgs = 3;                       // verse, chorus, bridge progressions

enum SectionKind { SecOff = 0, SecIntro, SecVerse, SecChorus, SecBridge, SecOutro, NumSectionKinds };
const char* sectionKindName(int kind);
int numBarChoices();
int barsFromIndex(int idx);                     // 1, 2, 4, 8, 16
int progForSection(int kind);                   // 0 verse, 1 chorus, 2 bridge (-1 for Off)
const char* progName(int prog);

const char* partName(int part);
int numStyles(int part);
const char* styleName(int part, int idx);
int numContours();
const char* contourName(int idx);

struct Note { int part = 0; double start = 0, len = 1; int pitch = 60, vel = 90; };

struct PartSettings {
    bool on = true;
    int style = 0;
    float density = 0.6f;       // how busy
    float variation = 0.3f;     // how much it deviates from the pattern / motif
    int octave = 0;             // -2..2
    float velocity = 0.8f;      // 0..1
    uint32_t seed = 1;
};

struct SongSettings {
    int keyRoot = 0, scale = 0, tempo = 100;
    float swing = 0.f;          // 0..1
    float humanize = 0.3f;      // velocity humanize
    struct Sec { int kind = 0; int bars = 4; };
    std::array<Sec, kSections> sec {};
    std::array<std::array<ProgSlot, kMaxProgSlots>, kProgs> prog {};
    std::array<int, kProgs> progLen { 4, 4, 4 };
    std::array<PartSettings, NumParts> part {};
    int contour = 0;
    int melodySpan = 14;        // semitones between lowest and highest melody note
    bool voiceLeading = true;
    int chordSpread = 0;        // see spreadName()
};

SongSettings defaultSong();
double sectionBeats(const SongSettings::Sec&);
double songBeats(const SongSettings&);

// Chord (offset above key root, type) resolved for a slot (type < 0 means "diatonic triad").
int resolveType(const SongSettings&, int rootOffset, int type);

// Notes of one section, starting at `offset` beats. `occurrence` is how many sections of the same kind came before.
std::vector<Note> renderSection(const SongSettings&, int sectionIdx, double offset = 0.0, int occurrence = 0);
// Whole arrangement. `loopSel` 0 = whole song, 1..8 = only that section. totalBeats receives the loop length.
std::vector<Note> renderLoop(const SongSettings&, int loopSel, double* totalBeats);

// New random progression for one of the three slots. Locked chords are kept.
void regenerateProgression(SongSettings&, int prog, int genre, float complexity, uint32_t seed);

// Standard MIDI file, one track per part (partMask bit p = part p). Channels: chords 1, melody 2, bass 3, drums 10.
int partChannel(int part);                      // 0-based MIDI channel
std::vector<uint8_t> exportMidi(const std::vector<Note>&, double bpm, unsigned partMask, const char* title);

// General MIDI drum notes used by the generator
namespace gm { constexpr int kick = 36, rim = 37, snare = 38, clap = 39, hatClosed = 42, tomLow = 45, hatOpen = 46, tomMid = 47,
                              tomHigh = 50, crash = 49, ride = 51, shaker = 70; }

} // namespace sc
