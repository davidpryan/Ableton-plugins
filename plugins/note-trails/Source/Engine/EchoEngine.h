// The echo engine: turns incoming notes into a trail of repeats. No JUCE, no allocation.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

using std::size_t;

namespace trails {

constexpr int kMaxRepeats = 16;
constexpr int kSteps = kMaxRepeats + 1;          // step 0 is the played (dry) note
constexpr int kNumScales = 9;                    // 0 = off
constexpr int kMaxPending = 8192, kMaxEvents = 8192;

enum class Curve { Even, Compound };

struct Settings {
    int repeats = 4;                             // 0..16
    int velocityPercent = 80;                    // 10..200, change per repeat
    Curve curve = Curve::Compound;
    int pitch = 0;                               // -12..12 semitones per repeat
    int scale = 0;                               // index into the scale list, 0 = off
    int root = 0;                                // 0..11
    bool fixedLength = false;                    // false: repeats last as long as the played note
    double gate = 0.5;                           // fixed length, as a fraction of the delay
    std::array<bool, kSteps> play = allOn();     // per-step mutes
    static constexpr std::array<bool, kSteps> allOn() {
        std::array<bool, kSteps> a {};
        for (auto& v : a) v = true;
        return a;
    }
};

struct Echo { int note = 0, velocity = 0; bool audible = false; };

// Moves a note to the nearest note of the scale; a tie goes the way the trail is heading.
int snapToScale(int note, int scale, int root, int direction);
// What repeat number k (0 = the played note) of a note sounds like.
Echo echoOf(int note, int velocity, int k, const Settings&);

struct InEvent {
    enum Type { NoteOn, NoteOff };
    Type type; int offset, note, velocity;
};

struct OutEvent { int offset; bool on; int note, velocity, step; };

struct EventList {
    std::array<OutEvent, kMaxEvents> e;
    int n = 0;
    void clear() { n = 0; }
};

class Engine {
public:
    void reset();                                // forgets everything, without note-offs
    // Drops all scheduled repeats and ends every sounding note.
    void releaseAll(int offset, EventList&);
    // delaySamples is the time between repeats for notes that start in this block.
    // inputs must be in time order.
    void process(const Settings&, double delaySamples, int numSamples,
                 const InEvent* inputs, int numInputs, EventList&);

    int pending() const { return size; }
    int sounding(int note) const { return count[(size_t) (note & 127)]; }

private:
    struct Scheduled { int64_t time; uint32_t order; bool on; uint8_t note, velocity, step; };
    struct Held {
        bool active = false, fixedLength = false;
        int64_t start = 0;
        int64_t delay = 0;
        uint32_t mask = 0;                       // steps still waiting for their note-off
        std::array<uint8_t, kSteps> notes {};
    };

    void noteOn(const Settings&, int64_t delay, int64_t at, int note, int velocity);
    void noteOff(int64_t at, int note);
    void push(int64_t time, bool on, int note, int velocity, int step);
    Scheduled pop();
    void drain(int64_t before, int64_t blockStart, EventList&);
    static bool earlier(const Scheduled&, const Scheduled&);

    std::array<Scheduled, kMaxPending> heap {};
    int size = 0;
    int reserved = 0;                            // note-offs owed by held keys
    std::array<Held, 128> held {};
    std::array<int, 128> count {};               // overlapping notes per pitch on the output
    std::array<int64_t, 128> struck {};          // when each pitch was last started
    int64_t now = 0;
    uint32_t nextOrder = 0;
};

} // namespace trails
