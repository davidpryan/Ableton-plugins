// Key Keeper - scale correction and in-key chord building (no JUCE).
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace kk {
using std::size_t;

constexpr int kMaxChord = 12;

struct Scale { const char* name; uint16_t mask; };     // bit n = n semitones above the key
constexpr uint16_t bits() { return 0; }
template <typename... T> constexpr uint16_t bits(int first, T... rest) { return (uint16_t) ((1u << first) | bits(rest...)); }

inline constexpr Scale kScales[] = {
    { "Major",            bits(0, 2, 4, 5, 7, 9, 11) },
    { "Natural Minor",    bits(0, 2, 3, 5, 7, 8, 10) },
    { "Harmonic Minor",   bits(0, 2, 3, 5, 7, 8, 11) },
    { "Melodic Minor",    bits(0, 2, 3, 5, 7, 9, 11) },
    { "Dorian",           bits(0, 2, 3, 5, 7, 9, 10) },
    { "Phrygian",         bits(0, 1, 3, 5, 7, 8, 10) },
    { "Lydian",           bits(0, 2, 4, 6, 7, 9, 11) },
    { "Mixolydian",       bits(0, 2, 4, 5, 7, 9, 10) },
    { "Locrian",          bits(0, 1, 3, 5, 6, 8, 10) },
    { "Phrygian Dominant",bits(0, 1, 4, 5, 7, 8, 10) },
    { "Double Harmonic",  bits(0, 1, 4, 5, 7, 8, 11) },
    { "Hungarian Minor",  bits(0, 2, 3, 6, 7, 8, 11) },
    { "Major Pentatonic", bits(0, 2, 4, 7, 9) },
    { "Minor Pentatonic", bits(0, 3, 5, 7, 10) },
    { "Blues",            bits(0, 3, 5, 6, 7, 10) },
    { "Major Blues",      bits(0, 2, 3, 4, 7, 9) },
    { "Hirajoshi",        bits(0, 2, 3, 7, 8) },
    { "In Sen",           bits(0, 1, 5, 7, 10) },
    { "Whole Tone",       bits(0, 2, 4, 6, 8, 10) },
    { "Half-Whole",       bits(0, 1, 3, 4, 6, 7, 9, 10) },
};
constexpr int kNumScales = (int) (sizeof(kScales) / sizeof(kScales[0]));
constexpr int kCustom = kNumScales;                    // the user's own scale

enum class Correct { Nearest, Up, Down, Block };
enum class Voicing { Close, Open, Drop2, Wide };

struct Settings {
    bool on = true;
    int key = 0;                        // pitch class
    int scale = 0;                      // index into kScales, or kCustom
    uint16_t custom = bits(0, 2, 4, 5, 7, 9, 11);
    Correct correct = Correct::Nearest;
    bool chords = false;
    int notes = 3;                      // 1..6
    int inversion = 0;                  // index of the chord tone that goes to the bottom
    Voicing voicing = Voicing::Close;
    bool octUp = false, octDown = false, colour = false;
    bool alter = false, sus = false, reach = false;   // momentary chord changes
    float addedLevel = 0.85f;           // velocity of every note but the played one
    bool keySwitches = false;           // C0, D0, E0 hold Alter, Sus, Reach
    int outChannel = 0;                 // 0 = as played
};

uint16_t scaleMask(const Settings&);                   // never empty
bool inScale(int note, const Settings&);
int correctNote(int note, const Settings&);            // -1 when filtered out

struct Voiced { int n = 0; std::array<uint8_t, kMaxChord> note {}; std::array<bool, kMaxChord> added {}; };
Voiced voice(int inputNote, const Settings&);          // ascending output notes for one key

struct Out { int offset; int channel; int note; int velocity; bool on; };   // channel 1..16
struct OutList {
    static constexpr int kMax = 4096;
    std::array<Out, kMax> e {};
    int n = 0;
    void add(const Out& o) { if (n < kMax) e[(size_t) n++] = o; }
    void clear() { n = 0; }
};

// Tracks which input keys own which output notes, so nothing is ever left hanging.
class Router {
public:
    void noteOn(const Settings&, int offset, int channel, int note, int velocity, OutList&);
    void noteOff(const Settings&, int offset, int channel, int note, OutList&);
    void revoice(const Settings&, int offset, OutList&);    // re-voice held keys (momentary buttons)
    void releaseAll(int offset, OutList&);
    void reset();

    // Settings with any held key switches added.
    Settings effective(const Settings&) const;
    // Output notes currently owned by an input key, for poly pressure.
    int outputsFor(int channel, int note, const Settings&, std::array<int, kMaxChord>& notes, int& outChannel) const;
    void heldInput(std::array<uint64_t, 2>&) const;
    void heldOutput(std::array<uint64_t, 2>&) const;

private:
    struct Key {
        bool held = false;
        uint8_t velocity = 0, outChannel = 1;
        uint32_t order = 0;
        Voiced out;
    };
    static int switchIndex(int note) { return note == 24 ? 0 : note == 26 ? 1 : note == 28 ? 2 : -1; }
    void start(int offset, int channel, int note, int velocity, bool added, float level, OutList&);
    void stop(int offset, int channel, int note, OutList&);
    void release(Key&, int offset, OutList&);

    std::array<std::array<Key, 128>, 16> keys {};
    std::array<std::array<uint16_t, 128>, 16> count {};
    std::array<std::array<bool, 3>, 16> switches {};
    uint32_t clock = 0;
};

} // namespace kk
