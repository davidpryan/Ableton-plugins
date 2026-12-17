// Drift Generator - JUCE-free generative engine.
//
// Four loops with independent phrase lengths (1-64 steps) and step rates run against one shared clock, so they
// slide in and out of phase (polymeter "drift", after Eno's tape loops). Everything is a pure function of
// (settings, seed, absolute step index): the same position always renders the same notes, so playback, jumps,
// freeze and Drag MIDI export agree exactly. No allocation happens in Scheduler::process.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace dg {

constexpr int kNumLoops = 4;
constexpr int kMaxLen = 64;
constexpr int kNumScales = 14;
constexpr int kNumRates = 6;
constexpr int kNumShapes = 8;
constexpr int kMaxEvents = 1024;      // per processed block
constexpr int kMaxPending = 512;      // sounding notes tracked for note-offs

const char* scaleName(int i);
int scaleSize(int i);
const int* scaleIntervals(int i);
const char* noteName(int pc);          // 0..11
const char* rateName(int i);
double rateBeats(int i);               // length of one step in quarter-note beats
const char* shapeName(int i);

// Scale degree (any integer, 0 = root) -> semitones above the root.
int degreeToSemitones(int scale, int degree);

struct LoopSettings {
    bool on = true;
    int length = 8;          // steps in the phrase, 1..64
    int rate = 1;            // index into rateBeats
    int octave = 0;          // -3..3
    float density = 0.5f;    // 0..1 overall probability scale
    int shape = 0;           // probability field shape
    float depth = 0.5f;      // how strongly the field shapes the probability
    int euclidPulses = 0;    // 0 = off
    int euclidRot = 0;
    float euclidMix = 0.5f;  // 0 = ignore Euclid, 1 = only Euclid hits
    float noteLen = 2.0f;    // in steps
    int velocity = 80;
    float velVar = 0.3f;
    float drift = 0.2f;      // 0 = the phrase repeats exactly, 1 = every cycle re-rolls
    int low = -4;            // pitch pool in scale degrees
    int high = 7;
    float chordBias = 0.5f;  // favour degrees 0, 2, 4
    int phase = 0;           // start offset in steps
    int channel = 1;         // MIDI channel 1..16
};

struct Settings {
    int scale = 7;
    int root = 0;
    int transpose = 0;
    uint32_t seed = 1;
    float chance = 1.f;      // global probability multiplier
    float humVel = 0.f;
    float humTime = 0.f;
    std::array<LoopSettings, kNumLoops> loops;
};

uint32_t mix32(uint32_t x);
float rnd01(uint32_t seed, uint32_t a, uint32_t b, uint32_t c);   // [0,1)

bool euclidHit(int pulses, int length, int rotation, int step);
float shapeValue(int shape, int step, int length, uint32_t seed);               // 0..1
float fieldProbability(const LoopSettings&, int step, uint32_t seed, int loop);  // 0..1, before global chance/drift

struct StepNote {
    bool play = false;
    int note = 60;
    int velocity = 80;
    double lenBeats = 0.25;
    double delayBeats = 0.0;   // humanize delay, always >= 0
};
// absStep = grid step index counted from beat 0 (phase offset is applied inside).
StepNote evalStep(const Settings&, int loop, int64_t absStep);

struct Event {
    enum Type : uint8_t { NoteOff = 0, NoteOn = 1 };
    Type type = NoteOn;
    uint8_t channel = 1, note = 60, velocity = 0, loop = 0;
    int sampleOffset = 0;
    int step = 0;              // phrase step (for UI)
};

struct EventList {
    Event e[kMaxEvents];
    int n = 0;
    void clear() { n = 0; }
    void add(const Event& ev) { if (n < kMaxEvents) e[n++] = ev; }
};

class Scheduler {
public:
    void reset();
    // Renders [beat0, beat0 + numSamples * beatsPerSample). Events are appended in time order (a note-off always
    // precedes the note-on that retriggers the same pitch). When inactive, no new notes start but pending note-offs still fire.
    void process(const Settings&, double beat0, double beatsPerSample, int numSamples, bool active, EventList& out);
    void allOff(int sampleOffset, EventList& out);   // note-off for everything sounding, then forget it
    int numSounding() const { return numPending; }

private:
    struct Pending { double offBeat; uint8_t channel, note; };
    void addPending(double offBeat, int channel, int note);
    int findPending(int channel, int note) const;
    void flushOffs(double upTo, double beat0, double beatsPerSample, int numSamples, EventList& out);
    Pending pending[kMaxPending];
    int numPending = 0;
    double lastEnd = -1.0;
};

// Standard MIDI file (format 0, 480 ppq) of `bars` 4/4 bars, rendered from beat 0 with every loop.
std::vector<uint8_t> exportMidi(const Settings&, int bars, double bpm);

} // namespace dg
