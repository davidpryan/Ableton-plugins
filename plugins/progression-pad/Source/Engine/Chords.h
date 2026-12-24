// Progression Pad - chord spelling, chord sets, naming and next-chord suggestions (no JUCE).
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace pp {

constexpr int kPads = 16;
constexpr int kMaxNotes = 10;

struct Chord {
    int n = 0;                                   // 0 = empty pad
    std::array<uint8_t, kMaxNotes> note {};      // ascending MIDI notes
    std::array<uint8_t, kMaxNotes> vel {};
    int root = 0;                                // pitch class used for naming, "add root" and root output
    bool edited = false;

    bool empty() const { return n == 0; }
    bool has(int midi) const;
    void add(int midi, int velocity = 96);       // keeps notes sorted; ignores duplicates and overflow
    void remove(int midi);
    void transpose(int semitones);               // notes and root; notes are kept inside 0..127
};

// "IV", "vi7", "bVIImaj9", "V7sus4", "iiø", "#ivdim7", "I/3". Numerals count from the major scale.
struct Symbol { int degree = 0; int bass = 0; std::vector<int> iv; };   // degree/bass: semitones above the key
bool parseSymbol(const std::string&, Symbol& out);

enum Style { Close = 0, Open, Rootless };
struct ChordSet {
    const char* name;
    const char* genre;
    int defaultRoot;                             // pitch class
    bool minor;
    Style style;
    const char* chords;                          // 16 symbols separated by spaces
};
const std::vector<ChordSet>& chordSets();        // the last one is "Empty"
int emptySetIndex();
std::array<Chord, kPads> buildSet(int setIndex, int rootPc);
Chord buildChord(const Symbol&, int rootPc, Style);

const char* pcName(int pc, bool flats);
std::string noteName(int midi, bool flats);      // middle C (60) = C3, as Live shows it
std::string chordName(const Chord&, bool flats);
std::string numeral(const Chord&, int keyPc);    // "" for an empty pad

// How well each pad follows `from`: 3 strong, 2 good, 1 colourful, 0 leftfield,
// -1 the same harmony or an empty pad.
std::array<int, kPads> suggest(const std::array<Chord, kPads>&, int from, int keyPc, bool minor);

} // namespace pp
