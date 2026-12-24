// Arp Weaver - the two-layer arpeggiator engine. JUCE-free, fixed-size storage, safe on the audio thread.
// "Warp" is the steady pulse layer, "Weft" the moving melody woven between it.
// Time is measured in "steps": position 3.0 is the start of the fourth step, whatever the rate.
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace weave {

using std::size_t;

constexpr int kMaxKeys = 32;
constexpr int kMaxSteps = 64;
constexpr int kWarpPatterns = 64;    // pattern 0 is silent
constexpr int kShapes = 40;
constexpr int kMaxShapeLen = 256;
constexpr int kMaxHits = 24;         // most notes one step can produce
constexpr float kHoldLength = 4.1f;  // a note length above 400% means "until the layer's next note"

enum class HoldMode { Off, Add, Replace, WhileHeld, Toggle };
enum class Ratchet { Mute, MuteOrDouble, Double, DoubleOrTriple, Triple, TripleOrQuad, Quad };
enum class Jump { Down2, Down2OrDown1, Down1, Down1OrUp1, Up1, Up1OrUp2, Up2 };
enum Part : uint8_t { Warp = 0, Weft = 1 };

struct Layer {
    bool on = true;
    float length = 0.8f;             // in steps (0.1..4, above 4 = hold)
    bool fixedVelocity = false;
    int velocityOffset = 0;          // -127..127, added to the played velocity
    int velocity = 100;              // used when fixedVelocity
    int octave = 0;                  // -2..2
};

struct Settings {
    HoldMode hold = HoldMode::Off;
    bool songSync = false;           // pattern position follows the song instead of restarting per chord
    float swing = 0.5f;              // 0.5 (straight) .. 0.75: where the off-beat 1/16 falls in its 1/8
    double stepBeats = 0.25;         // length of one step in quarter notes
    int steps = 16;                  // 4..64
    float humanize = 0.f;

    Layer warp, weft;
    int warpPattern = 1;
    int shape = 0;
    float density = 0.5f;
    int shift = 0;                   // -16..16 steps, moves the weft rhythm

    Ratchet ratchet = Ratchet::Double;
    float ratchetAmount = 0.f;
    bool ratchetWeftOnly = false;
    uint32_t ratchetSeed = 1;
    Jump jump = Jump::Up1;
    float jumpAmount = 0.f;
    bool jumpWeftOnly = true;
    uint32_t jumpSeed = 1;
};

// The held notes, lowest first, without duplicates.
struct Chord {
    int n = 0;
    std::array<uint8_t, kMaxKeys> note {}, velocity {};
    void add(int noteNumber, int vel);
};

// One note of one step, before humanising. 'at' and 'length' are in steps.
struct Hit { float at; float length; uint8_t note, velocity, part; };

// Everything step 'step' (0 .. steps-1) of pass 'cycle' plays. A pure function: the editor and the
// MIDI export show exactly what the engine plays. Sections switched off produce nothing.
int planStep(const Settings&, const Chord&, int step, int64_t cycle, Hit* out, int capacity);
// The shape as positions in a pool of 'n' notes; values below 0 or from n up mean other octaves.
int buildShape(int shape, int n, int* out, int capacity);
// Sixteen characters: '.' rest, 1 low, 2 top, 3 second, a = 1+2, b = 1+3, c = all three.
const char* warpPattern(int index);
const char* shapeName(int shape);

struct InEvent {
    enum Type { NoteOn, NoteOff, Sustain, AllOff };
    Type type = NoteOn;
    int offset = 0;
    int note = 0;                    // Sustain: 1 = pedal down, 0 = up
    int velocity = 0;
};

struct OutEvent { int offset; bool on; uint8_t note, velocity, part; };

struct EventList {
    static constexpr int kMax = 4096;
    std::array<OutEvent, kMax> e {};
    int n = 0;
    void clear() { n = 0; }
    // Note-offs must never be lost, so the last slots are reserved for them.
    void add(int offset, bool on, int note, int vel, int part) {
        if (n < (on ? kMax - 256 : kMax)) e[(size_t) n++] = { offset, on, (uint8_t) note, (uint8_t) vel, (uint8_t) part };
    }
};

struct Clock {
    bool hostSynced = false;         // true: hostPosition is authoritative (transport running)
    double hostPosition = 0.0;       // steps at the first sample of the block
    double stepsPerSample = 0.0;
    double chordWindow = 0.0;        // samples to wait after the first key, so a chord arrives whole
};

class Engine {
public:
    Engine() { reset(); }
    void reset();
    void process(const Settings&, const Clock&, int numSamples, const InEvent* in, int numIn, EventList& out);
    void silence(int offset, EventList& out);                 // release everything sounding
    void clearKeys(int offset, EventList& out);               // the Clear button
    void dropLatched(int offset, EventList& out);             // transport stop: forget released keys

    Chord chord() const;
    int numKeys() const { return nKeys; }
    int soundingNotes() const;
    int patternStep() const { return lastStep; }              // 0..steps-1 or -1
    int64_t patternCycle() const { return lastCycle; }
    void seed(uint32_t s) { rng = s ? s : 1u; }

private:
    struct Key { uint8_t note, velocity; bool down; };
    struct Pending { double at, length; uint8_t note, velocity, part; };
    struct Voice { double start, offAt; uint8_t part; bool on; };

    void handle(const Settings&, const Clock&, const InEvent&, double position, EventList&);
    void removeKey(int index);
    void pruneReleased(int offset, EventList&);
    void fireStep(const Settings&, EventList&, int offset);
    void startNote(const Pending&, int offset, EventList&);
    void stopNote(int note, int offset, EventList&);
    double stepTime(const Settings&, double step) const;
    int64_t firstStepAtOrAfter(const Settings&, double position) const;
    float random01();

    std::array<Key, kMaxKeys> keys {};
    int nKeys = 0;
    bool sustain = false;
    HoldMode mode = HoldMode::Off;

    static constexpr int kPending = 128;
    std::array<Pending, kPending> pending {};
    int nPending = 0;
    std::array<Voice, 128> voices {};

    double internalPos = 0.0, expectedPos = 0.0, earliest = 0.0;
    bool wasSynced = false;
    int64_t nextStep = 0, origin = 0;
    int lastStep = -1;
    int64_t lastCycle = 0;
    uint32_t rng = 0x9e3779b9u;
};

} // namespace weave
