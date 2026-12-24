// Note Shaper engine: filters and reshapes a live stream of MIDI notes. No JUCE, no allocation.
#pragma once
#include <array>
#include <stddef.h>
#include <cstdint>

namespace shaper {

enum class Order { SieveThenShape, ShapeThenSieve, ShapeSievedOnly };
enum class PitchMode { Offset, Fixed };
enum class VelMode { Offset, Fixed, Scale };
enum class LengthMode { Minimum, Maximum, Fixed };
enum class Priority { First, Low, High, Last };
enum class HoldMode { All, Latch, Chord };

constexpr int kCurvePoints = 5;
constexpr int kCurveX[kCurvePoints] = { 1, 32, 64, 96, 127 };

struct Settings {
    Order order = Order::SieveThenShape;

    bool pitchSieve = false, pitchInvert = false;
    int lowNote = 0, highNote = 127;
    bool velSieve = false, velInvert = false;
    int lowVel = 1, highVel = 127;

    bool pitchOn = false;
    PitchMode pitchMode = PitchMode::Offset;
    int semitones = 0, fixedNote = 60;
    bool octaveOn = false;
    int octave = 0;

    bool velOn = false;
    VelMode velMode = VelMode::Offset;
    int velOffset = 0, velFixed = 100, velScale = 100, velFloor = 1, velCeiling = 127;
    std::array<int, kCurvePoints> curve { 1, 32, 64, 96, 127 };

    bool lengthOn = false;
    LengthMode lengthMode = LengthMode::Fixed;
    double lengthSamples = 4410.0;

    bool polyOn = false;
    int voices = 4;
    Priority priority = Priority::Last;

    bool holdOn = false;
    HoldMode holdMode = HoldMode::Chord;

    bool nudgeOn = false;
    double nudgeSamples = 0.0;

    int channel = 1;        // main output
    int spillChannel = 0;   // where sieved-out and over-limit notes go; 0 = dropped
};

struct Event { int offset; int channel; int note; int velocity; bool on; };
struct EventList {
    static constexpr int kMax = 4096;
    std::array<Event, kMax> e {};
    int n = 0;
    void clear() { n = 0; }
    void add(const Event& ev) { if (n < kMax) e[(size_t) n++] = ev; }
};

struct InEvent { enum Type { NoteOn, NoteOff, AllOff }; Type type; int offset; int note; int velocity; };

// What happened to one key press, for the display. outNote is -1 when nothing was sent.
struct Report { int inNote = -1, inVel = 0, outNote = -1, outVel = 0; bool accepted = true; };

int curveValue(const std::array<int, kCurvePoints>& curve, int velocity);
int shapeVelocity(const Settings&, int velocity);
int shapePitch(const Settings&, int note);
bool passesSieve(const Settings&, int note, int velocity);

class Engine {
public:
    static constexpr int kMaxVoices = 256;
    static constexpr int kReports = 32;

    void reset();   // forgets everything without sending note-offs
    // in must be sorted by offset.
    void process(const Settings&, int numSamples, const InEvent* in, int numIn, EventList& out);
    void releaseAll(int offset, EventList& out);
    void dropHeld(const Settings&, int offset, EventList& out);   // lets go of notes only Hold is keeping
    int soundingCount() const;
    uint32_t reportCount() const { return reported; }   // key presses seen since reset
    const Report& report(uint32_t i) const { return reports[i % kReports]; }

private:
    struct Voice {
        bool used = false, started = false, keyDown = false, released = false, processed = false, spill = false;
        int key = 0, note = 0, vel = 0, channel = 1;
        uint64_t order = 0;
        long long onAt = 0, offAt = 0;
    };
    void advance(long long upTo, EventList&);
    void noteOn(const Settings&, long long t, int note, int velocity, EventList&);
    void noteOff(const Settings&, long long t, int note);
    void release(const Settings&, long long t, Voice&);
    void start(Voice&, long long t, EventList&);
    void stop(Voice&, long long t, EventList&);   // frees the voice, whether or not it has started

    std::array<Voice, kMaxVoices> voices {};
    std::array<std::array<uint8_t, 128>, 17> ringing {};   // voices sounding per channel and note
    std::array<bool, 128> down {};
    long long now = 0, blockStart = 0;
    uint64_t counter = 0;
    std::array<Report, kReports> reports {};
    uint32_t reported = 0;
};

} // namespace shaper
