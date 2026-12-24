// Grid Runner engine (JUCE-free): pattern data, edit tools and a sample-accurate step scheduler.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace gr {

constexpr int kMaxSteps = 32;
constexpr int kBanks = 4;
constexpr int kPerBank = 8;
constexpr int kPatterns = kBanks * kPerBank;
constexpr int kMaxPitch = 60;          // semitones above the root: five octaves
constexpr int kNumRates = 8;
constexpr int kNumDirections = 4;
constexpr int kNumScales = 8;

double rateBeats(int rate);            // step length in quarter notes
const char* rateName(int rate);
const char* directionName(int d);
const char* scaleName(int s);
bool inScale(int scale, int semitonesAboveRoot);

struct Step {
    uint8_t pitch = 12;                // semitones above the root, 0..kMaxPitch
    uint8_t vel = 100;                 // 1..127
    bool gate = false;
    bool tie = false;                  // hold this step's note into the next step
};

struct Pattern {
    std::array<Step, kMaxSteps> steps {};
    std::array<float, kMaxSteps> curve {};   // 0..1, sent as a MIDI CC
    int length = 16;                         // 1..32
    int rate = 4;                            // index into rateBeats (4 = 1/16)
    int direction = 0;                       // forward, reverse, ping-pong, random
    bool smooth = false;                     // curve glides between steps
    bool bipolar = false;                    // display only: centre line at 64
    bool isEmpty() const;
};

struct Bank {                          // all 32 patterns (4 banks of 8)
    std::array<Pattern, kPatterns> p {};
};

// ---- edit tools (all act on the first `length` steps) ----
void shiftSteps(Pattern&, int delta);                     // rotate notes and curve left (<0) or right (>0)
void transposePattern(Pattern&, int semitones);           // every step, clamped
void reversePattern(Pattern&);
void clearPattern(Pattern&);
void randomizeNotes(Pattern&, int scale, int lowPitch, int highPitch, float density, float ties, uint32_t seed);
void randomizeCurve(Pattern&, uint32_t seed);
void alterPattern(Pattern&, uint32_t seed);               // swaps notes around, keeps the rhythm

// Which of the pattern's steps plays at absolute step number n.
int stepIndexFor(const Pattern&, int64_t n);

// Compact text form of a pattern, used in saved state and factory presets.
std::vector<int> encode(const Pattern&);
bool decode(Pattern&, const std::vector<int>&);

struct Settings {
    int pattern = 0;                   // wanted pattern, 0..31
    int switchMode = 2;                // 0 now, 1 next beat, 2 end of pattern
    int root = 36;                     // MIDI note of pitch 0
    int transpose = 0;
    float swing = 0.f;                 // 0..1: delays every second step by up to a third of a step
    float gateLen = 0.6f;              // fraction of a step, 0.05..1
    int accent = 0;                    // added to every velocity
    bool mute = false;                 // no notes; the curve keeps running
    bool curveOn = true;
    int cc = 74;
    int channel = 1;
};

struct Event {
    enum Type : uint8_t { NoteOn, NoteOff, Control };
    Type type = NoteOn;
    int sampleOffset = 0;
    uint8_t channel = 1, data1 = 0, data2 = 0;
};

struct EventList {
    static constexpr int kMax = 1024;
    int n = 0;
    std::array<Event, kMax> e {};
    void clear() { n = 0; }
    void add(Event::Type t, int off, int ch, int d1, int d2) {
        if (n < kMax) e[(size_t) n++] = Event { t, off, (uint8_t) ch, (uint8_t) d1, (uint8_t) d2 };
    }
};

class Scheduler {
public:
    // Forget everything and release the sounding note at `offset`.
    void allOff(int offset, EventList&);
    void reset();                      // forget without emitting (also restores pattern to "none yet")
    // Plays [beat0, beat0 + numSamples * beatsPerSample). `beat0` is the position on the song grid.
    void process(const Bank&, const Settings&, double beat0, double beatsPerSample, int numSamples,
                 bool running, EventList&);
    int playingPattern() const { return current; }
    int playingStep() const { return step; }
    float curveValue() const { return lastCurve; }

private:
    void startStep(const Bank&, const Settings&, int64_t n, double onBeat, int offset, EventList&);
    void sendCurve(const Settings&, float value, int offset, EventList&);

    int current = -1, step = -1;
    int sounding = -1, soundingChannel = 1;
    double offBeat = -1.0;             // < 0: held by a tie
    int64_t lastStepNumber = INT64_MIN;
    int lastCcValue = -1, lastCc = -1, lastCcChannel = -1;
    float lastCurve = 0.f;
};

double onsetBeat(int64_t n, double stepBeats, float swing);

} // namespace gr
