// Chord Engine - music theory helpers (JUCE-free so they can be unit tested).
// Scales, chord types, chord spelling/identification, voicing, key detection, progression generation.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ce {

constexpr int kMaxChordNotes = 12;

// ---------------------------------------------------------------------------------------------
// Scales (index order is part of the saved state: only append)
struct ScaleDef { const char* name; int count; int steps[12]; };
int numScales();
const ScaleDef& scaleDef(int idx);
// The 7-note scale used to stack diatonic chords (pentatonic/blues/whole tone map to a parent scale).
std::array<int, 7> chordScale(int scaleIdx);
bool scaleIsMinorish(int scaleIdx);
bool inScale(int pitchClass, int rootPc, int scaleIdx);
int  snapToScale(int midiNote, int rootPc, int scaleIdx);       // nearest in-scale note (ties go down)

// ---------------------------------------------------------------------------------------------
// Chord types (index order is part of the saved state: only append)
struct ChordTypeDef { const char* name; const char* symbol; int count; int iv[7]; };
int numChordTypes();
const ChordTypeDef& chordType(int idx);

struct Identified {
    bool found = false;
    int rootPc = 0, type = 0, bassPc = 0;
    bool slash = false;                // bass differs from the root
};
Identified identifyChord(const std::vector<int>& midiNotes);
Identified identifyIntervals(const std::vector<int>& intervalsFromRoot, int rootPc);

const char* pcName(int pc, bool flats);
bool keyUsesFlats(int rootPc, int scaleIdx);
std::string chordName(const Identified&, bool flats);
std::string chordNameFromNotes(const std::vector<int>& midiNotes, bool flats);
std::string noteNameMidi(int midi, bool flats);             // "C3" style, middle C = C3
std::string romanNumeral(int rootPc, int type, int keyRootPc);

// ---------------------------------------------------------------------------------------------
// Diatonic chords. kind: see chordKindName()
int numChordKinds();
const char* chordKindName(int kind);
// Chord on scale degree (0-6). Returns intervals relative to chord root (ascending, can exceed 12).
std::vector<int> diatonicIntervals(int scaleIdx, int degree, int kind);
int diatonicRootOffset(int scaleIdx, int degree);            // semitones above key root
// Chord for the "white key = degree, black key = borrowed chord" layout (Scale source).
struct KeyChord { int rootOffset = 0; std::vector<int> iv; };
KeyChord chordForKeyPc(int keyPc, int scaleIdx, int kind);   // keyPc: pitch class of the pressed key, 0..11

// ---------------------------------------------------------------------------------------------
// Voicing
struct VoicingOpts {
    int inversion = 0;       // -3..+3
    int spread = 0;          // 0 close, 1 open, 2 drop 2, 3 drop 3, 4 double root
    int octave = 0;          // -2..+2
    int bass = 0;            // 0 off, 1 root -1 oct, 2 root -2 oct, 3 root+5th (-2 oct)
};
int numSpreads();
const char* spreadName(int);
int numBassModes();
const char* bassName(int);
// intervals relative to the root; rootNote is the MIDI note of the root. Returns ascending MIDI notes.
std::vector<int> voiceChord(const std::vector<int>& intervals, int rootNote, const VoicingOpts&);
// Choose the inversion (and octave) of `candidate` that moves least from `previous`.
std::vector<int> voiceLead(const std::vector<int>& previous, std::vector<int> candidate);
// Place a chord root into the octave window starting at lowNote (so root lies in [lowNote, lowNote+12)).
int placeRoot(int rootPc, int lowNote);

// ---------------------------------------------------------------------------------------------
// Key detection (Krumhansl-Schmuckler on a decaying pitch-class histogram)
struct KeyGuess { int rootPc = 0; bool minor = false; float confidence = 0.f; bool valid = false; };
KeyGuess detectKey(const std::array<float, 12>& histogram);

// ---------------------------------------------------------------------------------------------
// Progressions
struct ProgSlot { int rootOffset = 0; int type = -1; int beats = 4; int inversion = 0; bool locked = false; };
constexpr int kMaxProgSlots = 8;
int numGenres();
const char* genreName(int);
struct GenParams {
    int genre = 0;           // 0 = "Any" (Markov walk), others index genreName
    int scale = 0;           // key scale (decides major vs minor flavour)
    int length = 4;          // 1..8
    float complexity = 0.3f; // 0 triads .. 1 extended/secondary/borrowed chords
    uint32_t seed = 1;
    int beatsPerChord = 4;
};
// Fills slots [0,length); locked slots in `slots` are kept as they are.
void generateProgression(const GenParams&, std::array<ProgSlot, kMaxProgSlots>& slots);
// Genre progression library access (tokens like "I V vi IV").
int genreProgressionCount(int genre, bool minor);
const char* genreProgressionString(int genre, bool minor, int idx);
// Parse "I", "bVII", "ii7", "V7", "IVmaj7", "viidim", "iiø" ... -> root offset and chord type. false on failure.
// In a minor key (minorKey = true) plain upper-case III, VI and VII mean the flattened degrees (bIII, bVI, bVII).
bool parseNumeral(const std::string&, int& rootOffset, int& type, bool minorKey = false);

// Suggested next chords after the chord at rootOffset (semitones above the key root) as roman numeral tokens.
std::vector<std::string> suggestNext(int rootOffset, int type, bool minorKey);

// Chord sets for the Map page: 12 chords for consecutive keys starting at the base key.
int numChordSets();
const char* chordSetName(int);
// offsets are relative to each trigger key; entry count is 12 (some may be empty = n==0)
struct SetChord { int n = 0; std::array<int, kMaxChordNotes> off {}; };
std::array<SetChord, 12> buildChordSet(int setIdx, int baseKeyPc, int keyRootPc, int scaleIdx);

// Groove / arp rhythm presets used by the UI "preset" strip.
struct RhythmPreset { const char* name; const char* steps; };   // steps: 16 chars: '.' off, 'x' on, 'X' accent, 'g' ghost, '-' tie (extends previous)
int numRhythmPresets();
const RhythmPreset& rhythmPreset(int);

} // namespace ce
