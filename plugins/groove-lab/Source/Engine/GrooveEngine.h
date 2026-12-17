// Groove Lab - pure C++ pattern/humanizer engine (NO JUCE includes; unit-testable with g++).
// All times are quarter-note beats (ppq) unless a name says Sec or Ms.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace gl {

constexpr int kLanes = 8;
constexpr int kMaxSteps = 32;
constexpr int kNumStyles = 6;
constexpr int kNumGenres = 6;     // beat-school genres (genre 0 = off, 1..6 = the genres)
constexpr int kNumLessons = 4;    // lesson steps per genre
constexpr int kNumRandModes = 5;
constexpr int kNumRates = 4;      // 1/8, 1/16, 1/16T, 1/32
constexpr int kNumGrids = 3;      // 1/8, 1/16, 1/32

const char* styleName(int style);
const char* laneName(int lane);
const char* randModeName(int mode);
const char* rateName(int rate);
const char* gridName(int grid);
int defaultLaneNote(int lane);
double rateBeats(int rate);       // length of one step in beats
double gridBeats(int grid);       // swing / groove grid in beats

// ---------------------------------------------------------------------------------------------
// Pattern data. A step with vel == 0 is off. prob is a percentage 0..100. ratchet 1..4.
struct Step { uint8_t vel = 0, prob = 100, ratchet = 1; };
struct Pattern { std::array<std::array<Step, kMaxSteps>, kLanes> s {}; };
struct Bank { std::array<Pattern, 2> p {}; };   // pattern slots A and B (morph between them)

std::string encodeBank(const Bank&);            // hex string, stable format (saved in plug-in state)
bool decodeBank(const std::string&, Bank&);

// Deterministic randomness (hash based, so the same seed always gives the same result).
uint32_t hash32(uint32_t a, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0);
float rand01(uint32_t a, uint32_t b = 0, uint32_t c = 0, uint32_t d = 0);

// ---------------------------------------------------------------------------------------------
// Pattern generation (hand-written style templates -> weighted random choice).
struct GenOptions {
    int style = 0;               // 0 2-Step, 1 UK Garage, 2 Dubstep half-time, 3 Speed Garage, 4 Grime, 5 Broken Beat
    float density = 0.6f;        // 0..1
    float variation = 0.3f;      // 0..1
    uint32_t seed = 1;
    int steps = 16;              // 4..32
    bool probabilistic = false;  // write step probabilities instead of rolling the dice once
    uint32_t lockMask = 0;       // bit per lane: locked lanes are left alone
    int genre = 0;               // beat school: 0 = use `style`, 1..6 = Footwork, Amapiano, Dembow, Dilla Swing, Baile Funk, Phonk
    uint32_t laneMask = 0xFFu;   // lanes outside the mask stay empty (lessons add lanes one at a time)
};
float templateWeight(int style, int lane, int step16);   // 0..1 from the style template
float genreWeight(int genre, int lane, int step16);      // 0..1 from a beat-school genre template (genre 1..6)
void generate(Pattern&, const GenOptions&);              // fills unlocked lanes (and clears steps >= steps)
void mutate(Pattern&, const GenOptions&, float amount);  // small stylistic changes to unlocked lanes
void randomizeLane(Pattern&, int lane, int mode, const GenOptions&, uint32_t salt);
void clearPattern(Pattern&, uint32_t lockMask);
int countHits(const Pattern&, int lane);

// ---------------------------------------------------------------------------------------------
// Genre beat school: footwork, amapiano, dembow, Dilla swing, baile funk, phonk.
// Each genre has a template, a recommended feel (tempo, swing, lane push/pull) and a four-step
// lesson that builds the groove lane by lane.
struct GenreSetup {
    int bpm;                       // typical tempo
    float swing;                   // generator swing (0..0.75) on the 1/16 grid
    int steps;                     // pattern length in 16th steps
    float density, variation;
    std::array<float, kLanes> shift;   // per-lane push/pull in steps (-0.5..0.5)
};
const char* genreName(int genre);              // "Off" for 0
const GenreSetup& genreSetup(int genre);
const char* lessonTitle(int genre, int step);  // step 0..kNumLessons-1
const char* lessonText(int genre, int step);
uint32_t lessonLaneMask(int genre, int step);  // lanes that sound at this lesson step

// ---------------------------------------------------------------------------------------------
// Sequencer: turns a Bank into timed notes.
struct LaneSettings {
    bool mute = false, solo = false;
    int note = 36;
    int len = 16;          // 1..32 (different lengths per lane = polymeter)
    int rotate = 0;        // -16..16 steps
    float shift = 0.f;     // push/pull in fractions of a step (-0.5..0.5)
    int chainSrc = 0;      // 0 none, 1..8 = lane that triggers this one
    float chainProb = 0.5f;
};
struct SeqSettings {
    std::array<LaneSettings, kLanes> lane {};
    double stepBeats = 0.25;
    double swingGrid = 0.25;   // beats
    float swing = 0.f;         // 0..0.75
    float morph = 0.f;         // 0 = slot A, 1 = slot B
    bool reroll = true;        // probability dice re-rolled on every loop pass
    uint32_t seed = 1;
};
struct NoteEvt { double beat, lenBeats; int lane, note, vel; };

double swingWarp(double t, double gridBeats, double swing);   // delays every 2nd grid slot
bool laneAudible(const SeqSettings&, int lane);
Step effectiveStep(const Bank&, const SeqSettings&, int lane, int idx);
// Appends every event whose final start time lies in [b0, b1). Safe to call on adjacent windows.
void collectEvents(const Bank&, const SeqSettings&, double b0, double b1, std::vector<NoteEvt>& out);
// Standard MIDI file (type 0, 480 ppq) of `bars` bars, drums on channel 10.
std::vector<uint8_t> exportMidiFile(const Bank&, const SeqSettings&, int bars, double bpm);

// ---------------------------------------------------------------------------------------------
// Humanizer (also used on generated hits). Delays are always >= 0 because a plug-in cannot
// emit a note before it has received it: every note is held back by `latencyMs` so that
// quantizing and negative timing offsets can pull it earlier within that window.
struct HumSettings {
    double gridBeats = 0.25;
    float swing = 0.f;          // 0..0.75
    float quantize = 0.f;       // 0..1 pull toward the grid
    float spreadMs = 0.f;       // random timing, +/- ms
    float velSpread = 0.f;      // 0..1
    float velGroove = 0.f;      // -1..1 accent first half (+) or second half (-) of each grid pair
    float ghostChance = 0.f;    // 0..1
    float ghostVel = 0.4f;      // ghost velocity as fraction of the source hit
    double ghostOffsetBeats = 0.25;
    float latencyMs = 20.f;
    uint32_t seed = 1;
};
struct HumResult { double delayBeats; int vel; bool ghost; double ghostDelayBeats; int ghostVel; double ghostLenBeats; };
HumResult humanize(const HumSettings&, double bpm, double beat, int vel, uint32_t counter);

} // namespace gl
