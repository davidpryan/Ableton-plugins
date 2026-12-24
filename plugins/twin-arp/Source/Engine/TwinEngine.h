// Twin Arp - two independent polyphonic arpeggiators. JUCE-free, fixed-size storage, safe on the audio thread.
// Time is measured in quarter notes ("beats"); each arpeggiator divides it into its own steps.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace twin {

using std::size_t;

constexpr int kArps = 2;
constexpr int kSteps = 16;
constexpr int kRows = 4;          // notes per pattern step
constexpr int kMaxKeys = 32;
constexpr int kMaxOctaves = 4;
constexpr int kMaxVoices = 24;    // notes one arpeggiator can have sounding (long gates overlap)
constexpr int kThru = 2;          // OutEvent::source for keys no arpeggiator claims

enum class Direction { Up, Down, UpDown, Random, Played };

// A pattern step packs four rows of two bits each: 0 off, 1 = a third of a step, 2 = two thirds, 3 = full.
inline int cellLength(int step, int row) { return (step >> (row * 2)) & 3; }
inline int withCell(int step, int row, int length) { return (step & ~(3 << (row * 2))) | ((length & 3) << (row * 2)); }

struct ArpSettings {
    bool on = true;
    int low = 0, high = 127;          // input range
    double stepBeats = 0.25;
    Direction direction = Direction::Up;
    int octaves = 1;                  // 1..4
    bool repeat = false;              // every note plays twice
    bool hold = false;
    bool stepsOn = false;             // fixed cycle length in arpeggio mode
    int steps = 16;                   // 1..16, also the pattern length
    bool patternOn = false;
    bool velocityOn = false;          // velocities from the lane instead of the keys
    int shift = 0;                    // -16..16 steps
    int transpose = 0;                // -24..24 semitones
    float gate = 0.8f;                // 0.25..4 steps
    float shuffle = 0.f;              // 0..1: delays every second step by up to a third of a step
    int channel = 1;                  // 1..16
    std::array<uint8_t, kSteps> velocity { { 100,100,100,100, 100,100,100,100, 100,100,100,100, 100,100,100,100 } };
    std::array<uint8_t, kSteps> pattern {};
};

struct Settings { std::array<ArpSettings, kArps> arp; };

struct InEvent {
    enum Type { NoteOn, NoteOff, Sustain, AllOff };
    Type type = NoteOn;
    int offset = 0;
    int note = 0;                     // Sustain: 1 = pedal down, 0 = up
    int velocity = 0;
    int channel = 1;
};

struct OutEvent { int offset; bool on; uint8_t note, velocity, channel, source; };

struct EventList {
    static constexpr int kMax = 2048;
    std::array<OutEvent, kMax> e {};
    int n = 0;
    void clear() { n = 0; }
    // Note-offs must never be lost, so the last slots are reserved for them.
    void add(int offset, bool on, int note, int vel, int channel, int source) {
        if (n < (on ? kMax - 256 : kMax))
            e[(size_t) n++] = { offset, on, (uint8_t) note, (uint8_t) vel, (uint8_t) channel, (uint8_t) source };
    }
};

struct Clock {
    bool hostSynced = false;          // true: hostBeat is authoritative (transport running)
    double hostBeat = 0.0;            // at the first sample of the block
    double beatsPerSample = 0.0;
    double chordWindow = 0.0;         // samples to wait after the first key, so a chord arrives whole
};

struct Note { uint8_t note, velocity; };

class Engine {
public:
    void reset();
    void process(const Settings&, const Clock&, int numSamples, const InEvent* in, int numIn, EventList& out);
    // Release everything that is sounding (bypass, MIDI output turned off).
    void silence(int offset, EventList& out);
    // Forget latched notes that are no longer physically held (transport stop).
    void dropLatched(int offset, EventList& out);

    // The order an arpeggiator runs through its keys (before transpose). Returns the length.
    int sequence(int arp, const ArpSettings&, Note* dest, int capacity) const;

    int numKeys(int arp) const { return arps[(size_t) arp].nKeys; }
    int keyNote(int arp, int i) const { return arps[(size_t) arp].keys[(size_t) i].note; }
    int keyVelocity(int arp, int i) const { return arps[(size_t) arp].keys[(size_t) i].velocity; }
    int currentStep(int arp) const { return arps[(size_t) arp].lastStep; }   // 0..15 or -1
    int soundingCount(int arp) const;
    void seed(uint32_t s) { rng = s ? s : 1u; }

private:
    struct Key { uint8_t note, velocity; bool down; };
    struct Voice { bool active = false, tied = false; uint8_t note = 0, channel = 1; int row = -1; double offAt = 0.0; };
    struct Arp {
        std::array<Key, kMaxKeys> keys {};
        int nKeys = 0;
        bool holding = false, on = true;
        double anchor = 0.0;          // beat of step 0
        double stepBeats = 0.25;
        int64_t nextStep = 0, firstStep = 0;
        double earliest = 0.0;        // samples from the block start before which no step fires
        uint32_t counter = 0;         // steps played in this phrase
        int lastStep = -1;
        std::array<Voice, kMaxVoices> voices {};
    };

    void handle(const Settings&, const Clock&, const InEvent&, double beat, EventList&);
    void startPhrase(Arp&, const ArpSettings&, const Clock&, double beat, int offset);
    void fireStep(int arpIndex, const ArpSettings&, int offset, EventList&);
    void prune(int arpIndex, int offset, EventList&);
    void release(int arpIndex, Voice&, int offset, EventList&);
    void releaseAll(int arpIndex, int offset, EventList&);
    void sound(int source, int channel, int note, int velocity, int offset, EventList&);
    void unsound(int source, int channel, int note, int offset, EventList&);
    static double stepTime(const Arp&, const ArpSettings&, int64_t k);
    static int64_t firstStepAtOrAfter(const Arp&, const ArpSettings&, double beat);
    uint32_t random();

    std::array<Arp, kArps> arps {};
    std::array<std::array<uint8_t, 128>, 16> count {};  // who is holding each (channel, note) on the output
    std::array<uint8_t, 128> thru {};                   // channel of keys passed straight through (0 = none)
    bool sustain = false;
    double internalBeat = 0.0, expectedBeat = 0.0;
    bool wasSynced = false;
    uint32_t rng = 0x9e3779b9u;
};

} // namespace twin
