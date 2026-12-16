// Hat Roller - pure C++ pattern engine (NO JUCE includes; unit-testable with g++).
// All times are in quarter-note beats (ppq). One "cycle" = Settings::cycleBeats long.
#pragma once
#include <vector>
#include <array>
#include <cstdint>
#include <string>

namespace hat {

// Rate = note value of one repeat. Index into kRates (see HatEngine.cpp for beat lengths).
// 0:1/4 1:1/8 2:1/16 3:1/32 4:1/64   x   feel: 0 straight, 1 triplet, 2 dotted
constexpr int kNumRates = 5;
constexpr int kNumFeels = 3;
constexpr int kGridSteps = 16;          // custom pattern grid length

enum class PatternType : int {
    Straight = 0,   // plain note repeat at Rate
    TrapRoll,       // 1/8,1/8 then 1/16s then 1/32 burst, classic trap build
    Accelerate,     // rate speeds up across cycle (1/8 -> 1/16 -> 1/32 -> 1/64)
    Decelerate,     // reverse of Accelerate
    Stutter,        // pairs of fast hits then gap
    Ratchet,        // every step is split into `ratchetCount` fast hits
    Skip,           // dotted/skipping feel: hit, rest, hit-hit
    TripletBounce,  // triplet groups, accent on 1st
    Custom,         // uses the 16-step grid (gridOn / gridVel / gridRatchet)
    Count
};

struct Settings {
    PatternType pattern = PatternType::TrapRoll;
    int   rate  = 2;            // kRates index (1/16)
    int   feel  = 0;            // 0 straight 1 triplet 2 dotted
    int   cycleBeats = 4;       // roll length: 1,2,4,8,16 beats before pattern loops/restarts
    int   ratchetCount = 2;     // 1..6 (Ratchet pattern and Custom step ratchets default)
    float swing = 0.f;          // 0..0.75  delay of every 2nd grid slot (fraction of slot)
    float gate  = 0.5f;         // 0.05..2.0 note length as fraction of the slot
    float gateRamp = 0.f;       // -1..1 gate shortens (-) / lengthens (+) across cycle
    // velocity
    int   velStart = 100;       // 1..127
    int   velEnd   = 100;       // 1..127
    float velCurve = 0.f;       // -1..1 (neg = fast then slow, pos = slow then fast)
    float accent   = 0.f;       // 0..1 extra velocity on beat-aligned hits
    float humanizeVel  = 0.f;   // 0..1 random +/- up to 24 velocity
    float humanizeTime = 0.f;   // 0..1 random +/- up to 12% of slot
    // pitch ramp (semitones added to the input note)
    float pitchStart = 0.f;     // -24..24
    float pitchEnd   = 0.f;     // -24..24
    float pitchCurve = 0.f;     // -1..1
    bool  pitchQuantize = true; // round to whole semitones
    // generative
    float probability = 1.f;    // 0..1 chance each hit plays
    float density     = 1.f;    // 0..1 thins hits from the end of the cycle (roll "fade")
    uint32_t seed = 1;          // deterministic randomness
    // custom grid (Custom pattern): one grid step == one slot of Rate/Feel
    std::array<bool, kGridSteps>  gridOn{};
    std::array<float, kGridSteps> gridVel{};      // 0..1 multiplier
    std::array<int, kGridSteps>   gridRatchet{};  // 1..6
    Settings() { for (int i = 0; i < kGridSteps; ++i) { gridOn[i] = true; gridVel[i] = 1.f; gridRatchet[i] = 1; } }
};

struct NoteEvent {
    double startBeats = 0;      // relative to cycle start, 0 <= start < cycleBeats
    double lengthBeats = 0;
    int    pitchOffset = 0;     // semitones to add to the input note
    int    velocity = 100;      // 1..127
};

// Generate the full cycle (sorted by startBeats). Deterministic for a given Settings (incl. seed).
std::vector<NoteEvent> generateCycle(const Settings& s);

// Beats of one grid slot for rate/feel.
double slotBeats(int rate, int feel);

const char* patternName(PatternType p);
const char* rateName(int rate);
const char* feelName(int feel);

// --- Realtime scheduler -------------------------------------------------------------
// Drives output from a cached cycle. Call process() per audio block with the block's ppq range.
struct ScheduledNote {
    int    sampleOffset;        // within block
    bool   noteOn;
    int    note;                // final MIDI note (input note + offset, clamped 0..127)
    int    velocity;
};

class Scheduler {
public:
    void setSettings(const Settings& s);                 // regenerates cycle (call on message thread or when changed, allocation-OK outside audio thread is NOT guaranteed; keep it cheap)
    void reset();                                        // kill state
    // heldNote < 0 = nothing held. ppqStart = host ppq at block start (or internal clock). retrigger: restart cycle at noteOn instead of grid-locking.
    // Appends to `out`. Handles note-off of sounding notes when heldNote changes/released (emits off events).
    void process(double ppqStart, double beatsPerSample, int numSamples, int heldNote, int heldVelocity,
                 bool retriggerOnNoteOn, std::vector<ScheduledNote>& out);
private:
    struct Impl; // implemented in cpp via members below
    Settings settings_;
    std::vector<NoteEvent> cycle_;
    struct Pending { double offBeat; int note; };
    std::vector<Pending> pending_;
    int lastHeld_ = -1;
    double cycleOrigin_ = 0;
    double lastPpqEnd_ = -1;
};

// --- MIDI file export (Drag MIDI) ---------------------------------------------------
// Standard MIDI file, format 0, 480 PPQ, one track, tempo meta, `repeatCycles` cycles, channel 1.
std::vector<uint8_t> exportMidiFile(const Settings& s, int baseNote, int repeatCycles, double bpm);

} // namespace hat
