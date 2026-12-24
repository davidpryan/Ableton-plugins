// Riff Mutator engine: pattern data, mutation, playback scheduling and recording. No JUCE, and nothing
// that runs on the audio thread allocates.
#pragma once
#include <array>
#include <cstdint>
#include <string>

namespace rm {

constexpr int kTicks = 960;            // ticks per quarter note
constexpr int kMaxNotes = 256;
constexpr int kMaxSteps = 128;
constexpr int kSlots = 8;
constexpr int kNumRates = 11;
constexpr int kNumScales = 12;         // 0 = chromatic (no lock)

struct Note {
    int start = 0, length = 240;       // ticks
    int pitch = 60, velocity = 100;
    bool accent = false;               // set by the accent mutation
    uint8_t rand1 = 0, rand2 = 0;      // per-note random values for the two CC outputs
};

struct NoteList {
    int n = 0;
    std::array<Note, kMaxNotes> note {};
    bool add(const Note& x) { if (n >= kMaxNotes) return false; note[(size_t) n++] = x; return true; }
    void removeAt(int i) { for (int j = i; j < n - 1; ++j) note[(size_t) j] = note[(size_t) j + 1]; --n; }
    void clear() { n = 0; }
};

struct Pattern {
    int rate = 7;                      // index into rates (1/16)
    int steps = 16;
    int shuffle = 50;                  // 50 (straight) .. 75
    bool mutate = true;                // false: play the pattern exactly as written
    NoteList notes;
};
struct Bank { std::array<Pattern, kSlots> slot {}; };

enum Anchor { AnchorNone, AnchorFirst, AnchorDownbeats };

struct Amounts {
    double rhythm = 0, pitch = 0, octave = 0, order = 0, length = 0, accent = 0;   // 0..1
    double density = 0;                // -1 (thin out) .. +1 (fill in)
    double stray = 1.0;                // 0..2, scales all of the above
    int anchor = AnchorFirst;
    int root = 0, scale = 0;           // scale lock
};

const char* rateName(int rate);
int rateTicks(int rate);
const char* scaleName(int scale);
const char* noteName(int pitchClass);
bool inScale(int pitch, int root, int scale);
int snapToScale(int pitch, int root, int scale);
void detectKey(const NoteList&, int& root, int& scale);

inline int stepTicks(const Pattern& p) { return rateTicks(p.rate); }
inline int loopTicks(const Pattern& p) { return rateTicks(p.rate) * p.steps; }

// Deterministic: the same pattern, amounts and seed always give the same result.
// Returns the source untouched when p.mutate is false.
void mutate(const Pattern& p, const Amounts& a, uint32_t seed, NoteList& out);

// Sort by time, clip to the loop and stop same-pitch notes overlapping.
void tidy(NoteList&, int loop);

// Change the step size, keeping every note on the same step.
void setRate(Pattern&, int rate);
void rotate(Pattern&, int steps);

std::string writeBank(const Bank&);
bool readBank(const std::string&, Bank&);

// ---- playback ----
struct Event {
    enum Type { NoteOn, NoteOff, Control };
    Type type = NoteOn;
    int offset = 0, channel = 1, data1 = 0, value = 0;
};
struct EventList {
    static constexpr int kMax = 1024;
    int n = 0;
    std::array<Event, kMax> e {};
    void add(const Event& x) { if (n < kMax) e[(size_t) n++] = x; }
    void clear() { n = 0; }
};

struct PlaySettings {
    double gate = 1.0;                 // note length scale
    int shift = 0;                     // rotate playback by this many steps
    int transpose = 0;
    double velocityScale = 1.0;
    int channel = 1, accentChannel = 0;   // 0: accents stay on the main channel
    int cc1 = 0, cc2 = 0;              // 0: off
    bool bipolar = false;              // random CCs stay around the middle (32..95)
    int evolve = 0;                    // 0: off, else a new variation every N loops
    uint32_t seed = 1;
};

class Player {
public:
    // Emit everything between beat and beat + samples * beatsPerSample.
    void process(const Pattern& p, const Amounts& a, const PlaySettings& s,
                 double beat, double beatsPerSample, int samples, EventList& out);
    void stop(EventList& out, int offset);
    void reset();
    void invalidate() { valid = false; }             // pattern or amounts changed
    int playingStep() const { return step; }
    uint32_t playingSeed() const { return lastSeed; }

private:
    struct Held { bool on = false; int pitch = 0, channel = 1; double off = 0; };
    std::array<Held, 64> held {};
    NoteList rendered;
    bool valid = false;
    uint32_t lastSeed = 0;
    int step = -1;
};

// ---- recording ----
class Recorder {
public:
    void reset();
    // step record: keys held together share a step, releasing the last one moves on
    void stepOn(Pattern&, int pitch, int velocity);
    void stepOff(Pattern&, int pitch);
    void rest(Pattern&);
    void tie(Pattern&);
    void deleteLast(Pattern&);
    // live record: tick is the position inside the loop
    void liveOn(Pattern&, int tick, int pitch, int velocity, bool quantise);
    void liveOff(Pattern&, int tick, int pitch);
    int cursor() const { return pos; }

private:
    int pos = 0, lastStart = -1;
    std::array<bool, 128> down {};
    int numDown = 0;
    struct Open { bool on = false; int start = 0; };
    std::array<Open, 128> open {};
};

} // namespace rm
