// Riff and Step - pure C++ engine (NO JUCE includes; unit-testable with g++).
// Multi-lane step sequencer with independent lane lengths (polymeter), plus a constrained-random riff generator.
// All times are quarter-note beats (ppq). Event generation is STATELESS: it is a pure function of the
// absolute beat position, settings and pattern, so loops, jumps, freeze and export all render identically.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace rs {

constexpr int kMaxSteps = 32;

// ---- lanes -----------------------------------------------------------------------------------
enum Lane : int {
    Trig = 0,   // 0 rest, 1 note, 2 tie (holds previous note through this step)
    Pitch,      // scale degree relative to root, -21..21 (degree 0 = root; chromatic scale = semitones)
    Octave,     // -3..3
    Velocity,   // 1..127
    Length,     // 5..400  (% of step)
    Prob,       // 0..100  (% chance the step plays)
    Ratchet,    // 1..8    (repeats inside the step)
    Slide,      // 0/1     (legato: note overlaps the next, synth glides)
    CcA,        // 0..127  (sent as CC at the lane's step boundaries)
    CcB,        // 0..127
    NumLanes
};

struct LaneInfo { const char* name; const char* shortName; int minV, maxV, defV; const char* help; };
const LaneInfo& laneInfo(int lane);

enum Direction : int { Forward = 0, Reverse, PingPong, RandomDir, NumDirections };
const char* directionName(int d);

// lane speed = lane steps per global step. index into kLaneSpeeds.
constexpr int kNumSpeeds = 7;
constexpr int kDefaultSpeed = 3;
double laneSpeed(int idx);
const char* laneSpeedName(int idx);

struct LaneCfg {
    int length = 16;            // 1..32
    int direction = Forward;
    int speed = kDefaultSpeed;
};

struct Pattern {
    std::array<std::array<int16_t, kMaxSteps>, NumLanes> v {};
    std::array<LaneCfg, NumLanes> cfg {};
    std::array<bool, kMaxSteps> stepLock {};    // locked steps survive every dice / generate
    std::array<bool, NumLanes> laneLock {};     // locked lanes survive every dice / generate
    Pattern();                                  // init pattern: simple 16-step root-note line
    void clearLane(int lane);                   // reset a lane to its default values
    void setAllLengths(int len);
    void rotateLane(int lane, int steps);       // rotate within lane length (positive = later)
    void reverseLane(int lane);
    void doubleLane(int lane);                  // copy first half over second half (length stays)
    void fillLane(int lane, int value);
    int  get(int lane, int step) const { return v[(size_t) lane][(size_t) step]; }
    void set(int lane, int step, int value);    // clamps to lane range
    std::string toString() const;               // compact text form for state / presets
    bool fromString(const std::string&);        // false if malformed (pattern then unchanged)
    bool operator==(const Pattern& o) const { return v == o.v && stepLock == o.stepLock && laneLock == o.laneLock && sameCfg(o); }
private:
    bool sameCfg(const Pattern& o) const;
};

// ---- scales ----------------------------------------------------------------------------------
constexpr int kNumScales = 22;
const char* scaleName(int idx);
int scaleSize(int idx);
int degreeToSemitones(int scaleIdx, int degree);   // any integer degree (wraps octaves)
int snapSemitoneToScale(int scaleIdx, int semis);  // nearest scale tone (down on ties)
const char* noteName(int pc);                       // "C", "C#" ...

// ---- global playback settings ---------------------------------------------------------------
struct Settings {
    int   rate = 2;             // 0 1/4  1 1/8  2 1/16  3 1/32
    int   feel = 0;            // 0 straight 1 triplet 2 dotted
    float swing = 0.f;          // 0..0.75
    float gate = 1.f;           // 0.1..2 multiplier on the Length lane
    int   scale = 5;            // index into scales (default: Natural Minor)
    int   root = 0;             // 0..11
    int   octaveOffset = 0;     // -3..3
    int   transpose = 0;        // semitones, added after scale mapping (live: MIDI input, manual)
    float chance = 1.f;         // global multiplier on Prob lane
    float humanizeVel = 0.f;    // 0..1
    float humanizeTime = 0.f;   // 0..1
    uint32_t seed = 1;          // drives probability, humanize and random lane direction
    int   ccANumber = 1;        // CC number for lane CC A
    int   ccBNumber = 74;       // CC number for lane CC B
    bool  ccAOn = false;
    bool  ccBOn = false;
    int   baseMidi = 60;        // MIDI note of scale root (octave 0)
};

double stepBeats(const Settings&);                 // one global step in beats (rate + feel)

struct NoteEvent {
    double start = 0, length = 0;   // beats
    int note = 60, velocity = 100;
    bool slide = false;             // overlaps the next note (legato)
    int step = 0;                   // trig-lane step index inside the lane (for UI highlight)
};
struct CcEvent { double start = 0; int cc = 1, value = 0; };

// Index of a lane's step at an absolute lane-step counter (applies direction + length). Deterministic.
int mapLaneIndex(const Pattern&, int lane, int64_t counter, uint32_t seed);
// Lane step counter active at absolute beat `beat` (floor of beat / lane step length).
int64_t laneCounterAt(const Settings&, const Pattern&, int lane, double beat);

// Generate every note/CC whose START lies in [beatStart, beatEnd). Appends; does not clear outputs.
// Notes are sorted by start. Absolute beats (beatStart may be any value >= 0).
void generateRange(const Settings&, const Pattern&, double beatStart, double beatEnd,
                   std::vector<NoteEvent>& notes, std::vector<CcEvent>& ccs);

// Length in beats after which every lane realigns (lcm of lane periods, capped at 64 beats).
double patternPeriodBeats(const Settings&, const Pattern&);

// ---- riff generator -------------------------------------------------------------------------
enum class RiffStyle : int { Random = 0, Walk, ChordTones, Motif, Bass, Count };
const char* riffStyleName(int idx);

struct RiffSettings {
    int   style = (int) RiffStyle::Walk;
    int   length = 16;          // 1..32 (applies to every unlocked lane when generating whole riff)
    float density = 0.7f;       // 0..1 chance a step carries a note
    float repeat = 0.2f;        // 0..1 chance a note repeats the previous pitch
    float leap = 0.25f;         // 0..1 chance of a jump larger than a step
    float contour = 0.f;        // -1..1 tendency to rise (+) or fall (-)
    int   rangeLow = -4;        // lowest scale degree used
    int   rangeHigh = 7;        // highest scale degree used
    float octaveJump = 0.08f;   // 0..1 chance a note moves an octave (Octave lane)
    float accent = 0.25f;       // 0..1 chance of accented velocity
    float velVar = 0.3f;        // 0..1 velocity spread
    int   velBase = 90;         // 1..127
    float lengthVar = 0.3f;     // 0..1 note-length variation
    float slide = 0.1f;         // 0..1 chance of a slide
    float tie = 0.08f;          // 0..1 chance a step is a tie
    float ratchet = 0.08f;      // 0..1 chance of a ratchet
    float chanceVar = 0.f;      // 0..1 share of steps with Prob < 100
    bool  downbeat = true;      // force step 1 to be a note
    uint32_t seed = 1;
};

// Re-roll the given lane only (Riffer-style per-parameter dice). Locked steps and a locked lane are kept.
void randomizeLane(Pattern&, int lane, const RiffSettings&, const Settings&);
// Re-roll all unlocked lanes (Trig first so other lanes can follow rests). Applies rs.length to unlocked lanes.
void generateRiff(Pattern&, const RiffSettings&, const Settings&);
// Re-roll only a fraction (0..1) of the unlocked steps across Trig/Pitch/Octave/Velocity/Length.
void evolveRiff(Pattern&, const RiffSettings&, const Settings&, float amount);
// Fill the Trig lane (up to its length) with a Euclidean rhythm. rotation shifts later.
void applyEuclid(Pattern&, int pulses, int rotation);
// Snap every pitch step to the nearest tone of `scale` when the pitch lane is chromatic-style (semitone input).
void quantizePitchLane(Pattern&, int fromScale, int toScale);

// ---- realtime scheduler ---------------------------------------------------------------------
struct ScheduledEvent {
    enum Type : int { NoteOn = 0, NoteOff, Cc } type = NoteOn;
    int sampleOffset = 0;
    int a = 0;          // note number or cc number
    int b = 0;          // velocity or cc value
    bool slide = false; // NoteOn only: overlaps previous note
    int step = 0;       // NoteOn only
};

class Scheduler {
public:
    Scheduler();
    void setSettings(const Settings&);
    void setPattern(const Pattern&);
    void reset();                    // forget sounding notes (caller must send note-offs first)
    void panic(int sampleOffset, std::vector<ScheduledEvent>& out);   // emit note-offs for everything still held
    // Render [ppqStart, ppqStart + numSamples*beatsPerSample). `active` false = emit nothing new, but pending
    // note-offs still fire. Appends to out (not sorted across types; caller sorts, note-offs first on ties).
    void process(double ppqStart, double beatsPerSample, int numSamples, bool active, std::vector<ScheduledEvent>& out);
    int  numPending() const { return (int) pending_.size(); }
private:
    struct Pending { double offBeat; int note; };
    Settings s_;
    Pattern p_;
    std::vector<Pending> pending_;
    std::vector<NoteEvent> notes_;
    std::vector<CcEvent> ccs_;
};

// ---- MIDI file export (Drag MIDI) -----------------------------------------------------------
// Standard MIDI file format 0, 480 PPQ, tempo meta, `bars` 4/4 bars, channel 1..16 (1-based).
std::vector<uint8_t> exportMidiFile(const Settings&, const Pattern&, int bars, double bpm, int channel);

// ---- deterministic RNG ----------------------------------------------------------------------
struct Rng {
    uint64_t s;
    explicit Rng(uint64_t seed = 1) : s(seed * 0x9E3779B97F4A7C15ULL + 0x1234567ULL) { next(); next(); }
    uint32_t next() { s += 0x9E3779B97F4A7C15ULL; uint64_t z = s; z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
                      z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL; return (uint32_t) ((z ^ (z >> 31)) >> 16); }
    float uni() { return (float) (next() & 0xFFFFFF) / 16777216.f; }                 // [0,1)
    int range(int lo, int hi) { return hi <= lo ? lo : lo + (int) (next() % (uint32_t) (hi - lo + 1)); } // inclusive
    bool chance(float p) { return uni() < p; }
};
uint32_t hash32(uint32_t a, uint32_t b, uint32_t c = 0);   // stateless hash -> uint32
float hashUni(uint32_t a, uint32_t b, uint32_t c = 0);     // [0,1)

} // namespace rs
