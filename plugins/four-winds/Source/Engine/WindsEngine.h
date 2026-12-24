// Four Winds engine (JUCE-free): four note generators, freeze takes and a sample-accurate scheduler.
// Everything random is a pure function of (variation, line, cycle, step), so a song position always
// sounds the same and the screen, the MIDI export and the audio thread agree.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace fw {

constexpr int kLines = 4;
constexpr int kNumRates = 14;
constexpr int kNumScales = 16;
constexpr int kNumOutputs = 5;
constexpr int kMaxSteps = 32;

double rateBeats(int rate);              // step length in quarter notes
bool rateShuffles(int rate);
const char* rateName(int rate);
const char* scaleName(int scale);
const char* outputName(int mode);
const char* lineName(int line);
bool inScale(int scale, int semitonesAboveKey);

struct Line {
    bool on = true;
    int steps = 16;                      // 1..32, pattern length in steps of `rate`
    int rate = 7;                        // index into rateBeats (7 = 1/16)
    int shift = 0;                       // -4..4 sixteenths
    int density = 4;                     // 1..32 Euclidean hits (limited to steps)
    float patVary = 0.f;                 // 0..1
    float bias = 0.f;                    // -1 removes hits .. +1 adds them
    float length = 0.8f;                 // 0.1..2 of a step
    float lenVary = 0.f;
    int velocity = 100;
    float velVary = 0.f;
    float pitchVary = 0.f;
    float spread = 0.5f;                 // 0 near the base note, 0.5 even, 1 the ends of the range
    int high = 12, low = 0;              // range in semitones above / below the base note, 0..24
    int offset = 0;                      // -24..24
    bool freezable = true;               // false: stays live inside the freeze zone
};

struct Settings {
    std::array<Line, kLines> line {};
    int base = 60;                       // MIDI note the lines are built around
    int globalSteps = 16;                // all lines restart after this many sixteenths
    float masterVary = 1.f;              // 0..2, scales every "vary" amount
    int variation = 1;                   // the random seed
    bool evolve = true;                  // false: every cycle is the same
    bool toScale = true;
    int key = -1;                        // 0..11, or -1 = the base note
    int scale = 1;
    int octave = 0;
    int output = 0;                      // Poly, Mono high, Mono low, Mono last, Mono line
    int channel = 1;
    bool split = false;                  // line n on channel + n
    bool mute = false;
    int freezeStart = 0, freezeLen = 0;  // sixteenths within the cycle
};

// What was playing when the freeze was taken. Knob changes leave a take alone.
struct Take {
    bool valid = false;
    std::array<Line, kLines> line {};
    int globalSteps = 16;
    float masterVary = 1.f;
    int variation = 1;
    int64_t cycle = 0;
};
Take captureTake(const Settings&, int64_t cycle);

struct Note {
    double pos = 0.0;                    // beats from the start of the cycle
    double len = 0.25;                   // beats
    int semis = 0;                       // from the base note, before the scale
    int vel = 100;
    int line = 0;
    bool frozen = false;
};

double cycleBeats(int globalSteps);
bool euclidHit(int index, int hits, int steps);
int finalPitch(const Settings&, int semis);

struct NoteList {
    static constexpr int kMax = 1200;
    int n = 0;
    std::array<Note, kMax> v {};
};
// All notes of one cycle (freeze applied), in line order.
void cycleNotes(const Settings&, const Take&, int64_t cycle, NoteList&);

struct Event {
    enum Type : uint8_t { NoteOn, NoteOff };
    Type type = NoteOn;
    int sampleOffset = 0;
    uint8_t channel = 1, data1 = 0, data2 = 0;
    uint8_t line = 0;
};

struct EventList {
    static constexpr int kMax = 2048;
    int n = 0;
    std::array<Event, kMax> e {};
    void clear() { n = 0; }
    void add(Event::Type t, int off, int ch, int d1, int d2, int line) {
        if (n < kMax) e[(size_t) n++] = Event { t, off, (uint8_t) ch, (uint8_t) d1, (uint8_t) d2, (uint8_t) line };
    }
};

class Scheduler {
public:
    void allOff(int offset, EventList&);  // releases everything and forgets the position
    // Plays [beat0, beat0 + numSamples * beatsPerSample), counted from the start of cycle 0.
    void process(const Settings&, const Take&, double beat0, double beatsPerSample, int numSamples, EventList&);
    int sounding() const;                 // number of held notes

private:
    struct Voice { bool on = false; int pitch = 0, channel = 1, line = 0; double end = 0.0; };
    static constexpr int kVoices = 64;
    struct Due { double beat; Note note; };

    void release(double upTo, double beat0, double bps, int numSamples, EventList&);
    void startBatch(const Settings&, const Due*, int count, int offset, EventList&);
    void startNote(const Settings&, const Due&, int offset, EventList&);

    std::array<Voice, kVoices> voices {};
    std::array<Due, NoteList::kMax> due {};
    NoteList scratch;
    double doneUpTo = -1.0;               // notes before this beat have been started
};

} // namespace fw
