// Low Walker - pure C++ bassline engine (no JUCE, no heap on the render path).
// A pattern is a pure function of its settings: the same settings always give the same line,
// so loops, jumps, freeze and MIDI export all agree. Times are quarter-note beats.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace lw {

constexpr int kMaxSteps = 64;
constexpr int kMinSteps = 16;
constexpr int kNumSlots = 8;        // stored patterns
constexpr int kNumGrooves = 64;     // source rhythms per bank
constexpr int kNumBanks = 2;
constexpr int kNumShapes = 18;      // variation shapes
constexpr int kNumRates = 11;
constexpr int kAccentThreshold = 110;   // velocities above this are accents

double rateBeats(int rateIndex);
const char* rateName(int rateIndex);
const char* shapeName(int shape);

/** Everything that defines one stored pattern, apart from hand edits. */
struct Settings {
    int   root = 36;            // MIDI note of the line's root
    int   steps = 16;           // 16..64
    int   rate = 7;             // index into the rate table (7 = 1/16)
    float shuffle = 50.f;       // 50 (straight) .. 75 percent
    int   shift = 0;            // -32..32 steps, positive = later
    int   onBank = 0, offBank = 0;
    int   onGroove = 20, offGroove = 12;    // 0..63, higher = busier
    int   onVel = 100, offVel = 86;         // 0 disables that note type
    float onLen = 0.6f, offLen = 0.5f;      // in steps
    int   shape = 0;
    float onVary = 0.f, offVary = 0.f;      // -1 simpler .. +1 busier
    float range = 1.f;          // 0..2, stretches intervals around the root
    int   minorness = 2;        // 0..4
    int   line = 1;             // which melodic line (seed), 1..999
    float movement = 0.5f;      // 0 = root only
    float slide = 0.1f;         // chance of sliding into the next note
    float accent = 0.2f;        // chance of an accent
};

struct Step {
    bool  on = false;
    bool  tie = false;          // holds into the next note (legato slide if the pitch differs)
    int   pitch = 0;            // semitones from the root
    int   velocity = 100;
    float length = 0.5f;        // in steps
};
using Steps = std::array<Step, kMaxSteps>;

/** Hand edits for one pattern. When a flag is set, that aspect is frozen in `steps`. */
struct Edits {
    bool manualRhythm = false;  // on / tie / velocity / length
    bool manualPitch = false;
    Steps steps {};
    std::string toString() const;
    bool fromString(const std::string&);    // false (and unchanged) if malformed
};

bool grooveHit(bool offbeat, int bank, int groove, int slot /* 0..15 */);
float shapeValue(int shape, double position01);
int applyMinorness(int semitones, int level);
int degreeToSemitones(int degree, int minorness);

Steps generate(const Settings&);                        // generator only
Steps resolve(const Settings&, const Edits&);           // generator + hand edits
void freezeRhythm(const Settings&, Edits&);             // copy current rhythm into the edits and lock it
void freezePitch(const Settings&, Edits&);
Settings randomised(const Settings&, uint32_t seed);    // new generator values, keeps root/steps/rate/shuffle/shift

struct Note {
    double start = 0, length = 0;   // beats, relative to the start of the loop
    int pitch = 36, velocity = 100;
    int step = 0;
    bool slide = false;             // overlaps the next note
};

struct Loop {
    std::array<Note, kMaxSteps> notes {};
    int count = 0;
    double length = 4.0;            // beats
};

struct Performance {
    int rootNote = -1;              // replaces Settings::root when >= 0
    int octave = 0;
    int minorFloor = 0;             // raise minorness to at least this (minor chord held)
    float velocityScale = 1.f;      // from how hard keys are played
    float velocityAdjust = 0.f;     // -1..1
    float lengthAdjust = 0.f;       // -1..1
};

Loop render(const Settings&, const Edits&, const Performance&);

// ---- following the player ----
struct Chord { int rootPc = -1; int rootNote = -1; bool minor = false; };
Chord findChord(const int* notes, int count);
int placeRoot(int pc, int nearNote);    // the note with pitch class pc closest to nearNote

std::vector<uint8_t> exportMidi(const Loop&, int loops, double bpm, int channel);

struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed) : s(seed * 0x9E3779B97F4A7C15ULL + 0x632BE59BD9B4E019ULL) { next(); }
    uint32_t next() { s += 0x9E3779B97F4A7C15ULL; uint64_t z = s; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
                      z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL; return (uint32_t) ((z ^ (z >> 31)) >> 16); }
    float uni() { return (float) (next() & 0xFFFFFF) / 16777216.f; }
    int range(int lo, int hi) { return hi <= lo ? lo : lo + (int) (next() % (uint32_t) (hi - lo + 1)); }
};

} // namespace lw
