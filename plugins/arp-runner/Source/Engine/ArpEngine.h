// Arp Runner - the arpeggiator engine. JUCE-free, fixed-size storage, safe on the audio thread.
// Time is measured in "steps": position 3.0 is the start of the fourth step, whatever the rate.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace arp {

using std::size_t;

constexpr int kSteps = 16;      // pattern length limit
constexpr int kMaxKeys = 32;
constexpr int kMaxOctaves = 4;
constexpr int kMaxSeq = 1024;

enum class Mode { Up, Down, UpDown, Random, Played };
enum class Insert { Off, Low, High, ThreeOne, FourTwo };
enum StepState : uint8_t { StepMute = 0, StepOn = 1, StepAccent = 2 };

struct Settings {
    Mode mode = Mode::Up;
    Insert insert = Insert::Off;
    int octaves = 1;              // 1..4
    int octaveShift = 0;          // -3..3
    bool hold = false;
    float gate = 0.6f;            // fraction of the step; 1 = tie into the next note
    float shuffle = 0.f;          // 0..1: delays every second step by up to a third of a step
    bool fixedVelocity = false;
    int velocity = 100;           // used when fixedVelocity
    int accent = 24;              // added on accented steps
    bool repeatSingle = true;     // false: a lone note sounds once
    bool restsAdvance = false;    // true: a muted step uses up its note; false: the note waits
    int patternLength = 16;       // 1..16
    std::array<uint8_t, kSteps> steps { { 1,1,1,1, 1,1,1,1, 1,1,1,1, 1,1,1,1 } };
};

struct InEvent {
    enum Type { NoteOn, NoteOff, Sustain, AllOff };
    Type type = NoteOn;
    int offset = 0;
    int note = 0;                 // Sustain: 1 = pedal down, 0 = up
    int velocity = 0;
};

struct OutEvent { int offset; bool on; uint8_t note; uint8_t velocity; };

struct EventList {
    static constexpr int kMax = 2048;
    std::array<OutEvent, kMax> e {};
    int n = 0;
    void clear() { n = 0; }
    // Note-offs must never be lost, so the last slots are reserved for them.
    void add(int offset, bool on, int note, int vel) {
        if (n < (on ? kMax - 64 : kMax)) e[(size_t) n++] = { offset, on, (uint8_t) note, (uint8_t) vel };
    }
};

struct Clock {
    bool hostSynced = false;      // true: hostPosition is authoritative (transport running, synced rate)
    double hostPosition = 0.0;    // steps at the first sample of the block
    double stepsPerSample = 0.0;
    double chordWindow = 0.0;     // samples to wait after the first key, so a chord arrives whole
};

struct Note { uint8_t note; uint8_t velocity; };

class Engine {
public:
    void reset();
    void process(const Settings&, const Clock&, int numSamples, const InEvent* in, int numIn, EventList& out);
    // Release whatever is sounding (bypass, arp switched off, MIDI output turned off).
    void silence(int offset, EventList& out);
    // Forget latched notes that are no longer physically held (transport stop).
    void dropLatched(const Settings&, int offset, EventList& out);

    // Note order for the current keys (for Random: the pool it draws from). Returns the length.
    int buildSequence(const Settings&, Note* dest, int capacity) const;

    int numKeys() const { return nKeys; }
    int keyNote(int i) const { return keys[(size_t) i].note; }
    int keyVelocity(int i) const { return keys[(size_t) i].velocity; }
    bool keyDown(int note) const;
    int sounding() const { return current; }              // MIDI note or -1
    int patternStep() const { return lastPatternStep; }   // 0..15 or -1
    int sequenceIndex() const { return lastSeqIndex; }    // position in buildSequence() or -1
    void seed(uint32_t s) { rng = s ? s : 1u; }

private:
    struct Key { uint8_t note, velocity; bool down; };

    void handle(const Settings&, const Clock&, const InEvent&, double position, EventList&);
    void removeKey(int index);
    void pruneReleased(int offset, EventList&);
    void startPhrase();
    void fireStep(const Settings&, int offset, EventList&);
    double stepTime(const Settings&, int64_t k) const;
    int64_t firstStepAtOrAfter(const Settings&, double position) const;
    uint32_t random();

    std::array<Key, kMaxKeys> keys {};
    int nKeys = 0;
    bool sustain = false, holding = false;

    double internalPos = 0.0;     // own clock, used when not host synced
    double expectedPos = 0.0;
    bool wasSynced = false;
    int64_t nextStep = 0;
    double earliest = 0.0;        // samples from the block start before which no step fires

    int current = -1;             // sounding note
    double offAt = 0.0;           // step position of its note-off
    bool tied = false;

    uint32_t counter = 0;         // notes taken from the sequence in this phrase
    bool singlePlayed = false;
    int lastPatternStep = -1, lastSeqIndex = -1;
    uint32_t rng = 0x9e3779b9u;
    std::array<Note, kMaxSeq> seq {};
};

} // namespace arp
