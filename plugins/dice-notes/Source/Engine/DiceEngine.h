// Dice Notes engine: randomizes a live stream of notes. No JUCE, no allocation in process().
#pragma once
#include <array>
#include <cstddef>
#include <cstdint>

namespace dice {

constexpr int kMaxSteps = 8, kMaxVoices = 256, kMaxEvents = 1024;

enum class Repeat { Free, SongPosition, NoteOrder };
enum class PitchMode { Semitones, Between, SetTo };
enum class OctaveDir { Both, Up, Down };
enum class VelMode { Offset, Between, SetTo };
enum class LenMode { SetTo, Between, Stretch, Shorten };
enum class CondReset { Never, OnPlay, After1s, After5s };

struct Settings {
    Repeat repeat = Repeat::Free;
    uint32_t seed = 1;
    bool syncChance = false;        // one roll decides pitch, octave, velocity, timing and length together
    bool chordAsOne = true;         // notes struck together pass or drop together

    float playChance = 1.f;
    bool condOn = false;
    int condLength = 4;             // 2..8
    std::array<bool, kMaxSteps> cond { true, true, true, true, true, true, true, true };
    CondReset condReset = CondReset::OnPlay;

    float pitchChance = 0.f;
    PitchMode pitchMode = PitchMode::Semitones;
    int pitchRange = 7, pitchLow = 48, pitchHigh = 72, pitchNote = 60;
    int root = 0;                   // 0 = C
    uint16_t scaleMask = 0xFFF;     // bit n = n semitones above the root
    bool snapAll = false;           // also pull unchanged notes into the scale

    float octaveChance = 0.f;
    int octaveRange = 1;
    OctaveDir octaveDir = OctaveDir::Both;

    float velChance = 0.f;
    VelMode velMode = VelMode::Offset;
    int velRange = 30, velLow = 60, velHigh = 120, velValue = 100;

    float timeChance = 0.f;
    double timeMax = 0.0;           // samples; notes are only ever delayed

    float lenChance = 0.f;
    LenMode lenMode = LenMode::Between;
    double lenA = 1.0, lenB = 1.0;  // beats
};

struct Event {
    enum Kind : uint8_t { Out, Rejected };
    int offset; bool on; int note, velocity, channel; Kind kind;
};

struct InEvent {
    enum Type : uint8_t { NoteOn, NoteOff, AllOff };
    Type type; int offset, note, velocity, channel;
};

struct EventList {
    std::array<Event, kMaxEvents> e;
    int n = 0;
    void clear() { n = 0; }
    bool add(const Event& ev) { if (n >= kMaxEvents) return false; e[(std::size_t) n++] = ev; return true; }
};

struct Clock {
    double sampleRate = 44100.0;
    double beatsPerSample = 2.0 / 44100.0;
    bool playing = false;
    double ppq = 0.0;               // host position at the start of the block
};

struct Routing {
    int outChannel = 0;             // 0 = same as input
    int rejectChannel = 0;          // 0 = rejected notes are dropped
};

int snapToScale(int note, int root, uint16_t mask);

class Engine {
public:
    void reset();                   // forgets sounding notes and counters; emits nothing
    void seedFree(uint32_t s) { freeBase = s; }
    void process(const Settings&, const Routing&, const Clock&, int numSamples,
                 const InEvent* in, int numIn, EventList& out);
    void flush(int offset, EventList& out);   // ends every sounding note and drops waiting ones
    int conditionStep() const { return lastStep; }
    int activeVoices() const;

private:
    struct Voice {
        bool used = false, started = false, held = false, rejected = false;
        int inNote = 0, inChannel = 1, note = 0, velocity = 0, channel = 1;
        long long on = 0, off = -1, maxOff = -1;   // off < 0: waits for the key
        long long delay = 0, extra = 0;
    };
    void noteOn(const Settings&, const Routing&, const Clock&, const InEvent&, long long at, EventList&);
    void noteOff(const InEvent&, long long at);
    void runUntil(long long t, EventList&);
    void end(Voice&, long long at, EventList&);
    float roll(const Settings&, uint64_t key, int stream) const;

    std::array<Voice, kMaxVoices> voices {};
    long long now = 0, blockStart = 0, lastInput = -1, groupTime = -1000000;
    uint64_t freeCounter = 0, order = 0, group = 0;
    uint32_t freeBase = 0x1234567u;
    int condCounter = 0, lastStep = -1;
    bool wasPlaying = false, groupPass = true;
    double expectedPpq = 0.0;
};

} // namespace dice
