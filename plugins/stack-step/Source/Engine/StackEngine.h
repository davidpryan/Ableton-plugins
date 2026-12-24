// Stack Step - polyphonic step sequencer engine (no JUCE).
// A bank holds 8 patterns, each with 4 variations of up to 32 steps. Every step stacks up to 12 notes and carries
// its own velocity, gate, repeats, chance, tie, arpeggio, strum, nudge and two control-lane values.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace ss {

constexpr int kPatterns = 8;
constexpr int kVariations = 4;
constexpr int kMaxSteps = 32;
constexpr int kMaxNotes = 12;
constexpr int kLanes = 2;

// ---- choices (order is saved in projects: only ever append) ----
constexpr int kNumRates = 13;
double rateBeats(int rate);                 // length of one step in quarter notes
const char* rateName(int rate);

constexpr int kNumScales = 21;
const char* scaleName(int scale);
const char* noteName(int pitchClass);

enum Direction { Forward, Reverse, PingPong, Pendulum, RandomOrder, Wander, kNumDirections };
const char* directionName(int d);

enum Arp { ArpOff, ArpUp, ArpDown, ArpUpDown, ArpRandom, ArpAsPlayed, kNumArps };
const char* arpName(int a);

enum Strum { StrumOff, StrumUp, StrumDown, StrumRandom, kNumStrums };
const char* strumName(int s);

constexpr int kNumChances = 12;             // 0 Always, 1-5 percentages, 6-11 "pass M of every N loops"
const char* chanceName(int c);

enum AutoSwitch { SwitchOff, SwitchNext, SwitchRandom, SwitchPairs, SwitchAAAB, kNumSwitches };
const char* switchName(int s);

enum LaneTarget { LaneOff, LaneCC, LaneBend, LanePressure, kNumLaneTargets };

constexpr int kNumShapes = 12;
const char* shapeName(int s);

// ---- data ----
struct Step {
    std::array<uint8_t, kMaxNotes> notes {};
    uint8_t count = 0;
    uint8_t velocity = 100;                 // 1..127
    uint16_t gate = 80;                     // percent of one step, 5..1600
    uint8_t repeats = 1;                    // 1..16
    uint8_t chance = 0;                     // index into chanceName
    uint8_t arp = ArpOff;
    uint8_t strum = StrumOff;
    uint8_t strumAmount = 40;               // 0..100
    int8_t nudge = 0;                       // -50..50 percent of a step
    std::array<int16_t, kLanes> lane { { -1, -1 } };    // 0..127, -1 = no change
    bool tie = false;                       // extends the previous step's notes through this one
    bool muted = false;

    bool has(int note) const;
    bool add(int note);                     // false when full or already there
    bool remove(int note);
    void toggle(int note) { if (!remove(note)) add(note); }
    void clearNotes() { count = 0; }
};

struct Variation {
    int length = 16;                        // 1..32
    int direction = Forward;
    std::array<Step, kMaxSteps> steps {};
};

struct Lane { int target = LaneOff; int cc = 1; int lag = 0; };

struct Pattern {
    int root = 0;                           // 0 = C
    int scale = 0;
    std::array<Lane, kLanes> lanes { { { LaneCC, 1, 0 }, { LaneCC, 74, 0 } } };
    std::array<Variation, kVariations> vars {};
};

struct Bank { std::array<Pattern, kPatterns> patterns {}; };

struct Settings {
    int pattern = 0, variation = 0;
    int autoSwitch = SwitchOff;
    int rate = 5;                           // 1/16
    double swing = 0.0;                     // 0..1
    double gateScale = 1.0;
    double velocityScale = 1.0;
    double density = 1.0;                   // scales every step's chance
    int transpose = 0;                      // semitones
    int keyShift = 0;                       // semitones from the home note (keyboard transpose)
    bool keyShiftInScale = false;
    bool legato = false;
    int channel = 1;
    uint32_t seed = 1;
    double humanVelocity = 0.0, humanTiming = 0.0;
};

struct Event {
    enum Type { NoteOn, NoteOff, Control, Bend, Pressure };
    int type = NoteOn;
    int offset = 0;                         // sample offset in the block
    int channel = 1;
    int data1 = 0;                          // note or CC number
    int value = 0;                          // velocity, CC value, pressure, or 14-bit bend
};

struct EventList {
    static constexpr int kCapacity = 4096;
    std::array<Event, kCapacity> e;
    int n = 0;
    void clear() { n = 0; }
    void add(int type, int offset, int channel, int data1, int value) {
        if (n < kCapacity) e[(size_t) n++] = Event { type, offset, channel, data1, value };
    }
};

// ---- pitch helpers ----
bool inScale(int note, int root, int scale);
int snapToScale(int note, int root, int scale);
int moveInScale(int note, int degrees, int root, int scale);        // degrees may be negative
int degreeNote(int degree, int root, int scale, int baseOctaveNote = 48);
int shiftedNote(int note, const Settings& s, int root, int scale);  // keyboard + knob transposition

// ---- order ----
int cycleLength(int length, int direction);
int stepIndexFor(int direction, int length, int posInCycle, int64_t absoluteStep, uint32_t seed);
int variationFor(int autoSwitch, int base, int64_t cycle, uint32_t seed);

// ---- editing ----
void applyShape(Step& step, int shape, int rootNote, int keyRoot, int scale);
void randomize(Variation& v, int keyRoot, int scale, int lowNote, uint32_t seed, bool properties);
void alterPitches(Variation& v, int keyRoot, int scale, uint32_t seed);      // keeps the rhythm
void rotate(Variation& v, int by);
void transposeSteps(Variation& v, int amount, bool inKey, int keyRoot, int scale);
void snapVariation(Variation& v, int keyRoot, int scale);

// ---- keyboard recording ----
class Recorder {
public:
    void reset();
    void setCursor(int c) { cursor = c; }
    int getCursor() const { return cursor; }
    // step mode: notes pressed together stack on one step, releasing them all moves on
    void stepNoteOn(Variation& v, int note, int velocity);
    void stepNoteOff(Variation& v, int note);
    void rest(Variation& v);
    void tie(Variation& v);
    // live mode: index = step being played, position in steps (fraction) for measuring the gate
    void liveNoteOn(Variation& v, int index, double position, int note, int velocity);
    void liveNoteOff(Variation& v, double position, int note);
    int heldCount() const { return held; }

private:
    void advance(Variation& v, int by);
    int cursor = 0, held = 0, extension = 0;
    std::array<bool, 128> down {};
    std::array<int, 128> liveIndex {};
    std::array<double, 128> liveStart {};
};

// ---- playback ----
class Sequencer {
public:
    void reset();                           // forget everything (no events)
    void stop(EventList& out, int offset);  // release all sounding notes and restore the bend wheel
    // Renders [startBeat, startBeat + numSamples * beatsPerSample). `stop` must be called after a jump.
    void process(const Bank& bank, const Settings& s, double startBeat, double beatsPerSample, int numSamples,
                 EventList& out);

    int playingPattern() const { return curPattern; }
    int playingVariation() const { return curVariation; }
    // step index sounding at `beat` (-1 before the first step) and position inside the cycle
    int indexAt(const Settings& s, const Variation& v, double beat, double* positionInCycle = nullptr) const;

private:
    struct Pending { double on = 0, off = 0; int note = 0, velocity = 100, channel = 1; };
    struct LanePoint { double time = 0, duration = 0; int lane = 0, target = 0, cc = 0, channel = 1; double value = 0; };
    struct LaneState {
        double from = 0, to = 0, start = 0, duration = 0;
        int target = 0, cc = 1, channel = 1, lastSent = -1;
        bool active = false;
    };
    static constexpr int kPending = 1024, kLanePoints = 32;

    void generate(const Bank& bank, const Settings& s, int64_t k, double blockStart);
    void push(double on, double off, int note, int velocity, int channel);
    void emitLanes(double beat, int offset, EventList& out);

    std::array<Pending, kPending> pending {};
    int numPending = 0;
    std::array<std::array<double, 128>, 16> offAt {};
    std::array<std::array<bool, 128>, 16> sounding {};
    int numSounding = 0;
    std::array<LanePoint, kLanePoints> points {};
    int numPoints = 0;
    std::array<LaneState, kLanes> lanes {};

    bool started = false;
    int64_t nextStep = 0, cycleStart = 0, cycle = 0;
    int64_t prevCycleStart = 0;
    int curPattern = 0, curVariation = 0;
};

// Standard MIDI file of `loops` passes through the chosen pattern.
std::vector<uint8_t> exportMidi(const Bank& bank, const Settings& s, int loops, double bpm);

// ---- text form (presets, state) ----
std::string writePattern(const Pattern& p);
bool readPattern(const std::string& text, Pattern& p);
std::string writeBank(const Bank& b);
bool readBank(const std::string& text, Bank& b);
// Compact factory notation: "0,2,4/v110/g50 . ~" (scale degrees from octave 3; "." rest, "~" tie)
Variation parseRiff(const char* riff, int keyRoot, int scale);

} // namespace ss
