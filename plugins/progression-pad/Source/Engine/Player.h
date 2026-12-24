// Progression Pad - pattern data, timeline editing, voicing and the MIDI player (no JUCE).
#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include "Chords.h"

namespace pp {

constexpr int kPatterns = 8;
constexpr int kMaxBars = 16;
constexpr int kMaxEvents = 128;
constexpr int kBarSteps = 16;                 // sixteenths per bar in 4/4

// A chord on the timeline. It points at a pad, so loading another set re-harmonises the sequence.
struct Event { int start = 0, len = 16, pad = 0, vel = 0; };   // start/len in sixteenths, vel is an offset

struct Settings {
    int set = 0, setRoot = 0;
    int bars = 4, snap = 0;                   // snap: 1 bar, 1/2, 1/4, 1/8, 1/16
    int shuffle = 50;                         // 50 (straight) .. 75
    int velMode = 0, velAmount = 0;           // original / fixed 100, plus offset
    int humanVel = 0, humanTime = 0;          // 0..100
    int bassMode = 0, bassBelow = 48;         // keep, remove detached bass, remove below note
    int addRoot = 0;                          // off, top, bottom, both
    int inversion = 0, spread = 0, lead = 0;  // -3..3; as is, drop 2, drop 3, wide; smooth voice leading
    int rangeLo = 0, rangeHi = 127;
};

struct Pattern {
    Settings s;
    std::array<Chord, kPads> pads {};
    std::array<Event, kMaxEvents> ev {};      // sorted by start, never overlapping
    int numEvents = 0;
};
using Bank = std::array<Pattern, kPatterns>;

int snapSteps(int snap);
void loadSet(Pattern&, int set, int root);    // replaces all 16 pads
void changeRoot(Pattern&, int root);          // transposes the pads, keeping edits
bool addEvent(Pattern&, int start, int len, int pad, int vel = 0);   // overwrites what it covers
void removeEvent(Pattern&, int index);
int eventAt(const Pattern&, int step);        // -1 if none
void copyBars(Pattern&, int fromBar, int toBar, int count);
std::vector<int> encode(const Pattern&);
bool decode(Pattern&, const std::vector<int>&);

// The notes a pad actually sends once inversion, spread, bass, root, range and octave are applied.
// `previous` (may be empty) is what smooth voice leading moves from.
Chord voiceChord(const Pattern&, int pad, const Chord& previous, int octave);

struct Globals {
    int pattern = 0, switchMode = 1;          // 0 immediately, 1 next bar
    int octave = 0, velocity = 0, channel = 1;
    bool rootOut = false;
    int rootChannel = 2, rootOctave = 1;      // octave 1: C1 is MIDI 36
};

struct MidiEv { int offset; bool on; uint8_t note, vel, channel; };
struct EventList {
    static constexpr int kMax = 2048;
    std::array<MidiEv, kMax> e;
    int n = 0;
    void clear() { n = 0; }
    void push(const MidiEv& m) { if (n < kMax) e[(size_t) n++] = m; }
};

class Player {
public:
    void prepare(double sampleRate);
    void reset();                                       // forget everything without sending note-offs
    void allOff(int offset, EventList&);
    void stopSequence(int offset, EventList&);          // also after a transport jump; it chases again
    // Plays the timeline for samples [from, to) of a block that starts at quarter-note `ppq`.
    void sequence(const Bank&, const Globals&, double ppq, double beatsPerSample, int from, int to, bool running, EventList&);
    void liveOn(const Bank&, const Globals&, int pad, int inVelocity, int offset, EventList&);   // inVelocity 0: ignore
    void liveOff(int offset, EventList&);
    void endBlock(int numSamples, EventList&);          // releases delayed (humanised) notes

    int playingPattern() const { return active; }
    int sequencePad() const { return seqPad; }
    int livePad() const { return liveHeld; }
    double position() const { return pos; }             // sixteenths into the loop, -1 when stopped
    const Chord& sounding() const { return last; }      // latest voiced chord

private:
    enum Source { Seq = 0, Live = 1 };
    struct Held { uint8_t note, channel, src; };
    struct Pending { long long at; uint8_t note, vel, channel, src; };
    void start(const Pattern&, const Globals&, Source, int pad, int extraVel, int inVelocity, int offset, EventList&);
    void stop(Source, int offset, EventList&);
    void noteOn(uint8_t note, uint8_t channel, uint8_t vel, uint8_t src, int offset, EventList&);
    void flush(int upTo, EventList&);
    float random();                                     // -1..1

    std::array<Held, 64> held {};
    int numHeld = 0;
    std::array<Pending, 64> pending {};
    int numPending = 0;
    std::array<std::array<uint8_t, 128>, 16> count {};
    Chord last;
    long long clock = 0;
    double sr = 44100.0, pos = -1.0;
    uint32_t rng = 0x1234567u;
    int active = -1, seqPad = -1, liveHeld = -1;
    long long seqId = -1, lastBar = -1;
    bool heldOverride = false;
};

} // namespace pp
