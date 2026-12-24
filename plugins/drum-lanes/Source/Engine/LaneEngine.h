// Drum Lanes engine: 8 lanes x 16 steps x 8 patterns. JUCE-free and allocation-free on the audio path.
// Everything is a pure function of (bank, song position), so loops and jumps replay identically.
#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace dl {

constexpr int kLanes = 8, kSteps = 16, kPatterns = 8, kMaxRepeat = 4;

enum Direction { Forward = 0, Reverse, PingPong, Random, kNumDirections };
constexpr int kNumRates = 10;
constexpr int kDefaultRate = 5; // 1/16

double rateBeats(int rate);          // length of one step in quarter notes
const char* rateName(int rate);
const char* directionName(int dir);
const char* laneName(int lane);

struct Step {
    uint8_t on = 0, velocity = 100, repeat = 1, chance = 100;
};
struct Lane {
    uint8_t length = kSteps, rate = kDefaultRate, direction = Forward;
    int8_t slide = 0;                // -50..50, percent of one step
    std::array<Step, kSteps> steps {};
};
struct Pattern {
    std::array<Lane, kLanes> lanes {};
};
struct Bank {
    std::array<Pattern, kPatterns> patterns {};
    std::array<uint8_t, kLanes> notes { 36, 38, 39, 42, 46, 45, 37, 56 };
    uint32_t seed = 1;
};

struct Settings {
    float shuffle = 0.f;             // 0..1, delays every second step
    float gate = 0.5f;               // note length as a fraction of a hit slot
    float chance = 1.f;              // scales every step's chance
    float velocity = 1.f;            // scales every velocity
    uint8_t muteMask = 0, soloMask = 0;
};

struct Hit {
    double time = 0.0;               // quarter notes from song start
    double length = 0.0;
    int lane = 0, note = 36, velocity = 100;
};

// Which of the lane's steps plays on the k-th tick of that lane.
int stepForTick(const Lane& lane, uint32_t seed, int laneIndex, long long tick);

// Writes every hit with start <= time < end into out (at most maxOut). Returns the count.
int collectHits(const Bank& bank, int pattern, const Settings& s, double start, double end, Hit* out, int maxOut);

// Editing tools (message thread).
void randomiseLane(Lane& lane, int laneIndex, uint32_t seed);
void shiftLane(Lane& lane, int amount);
void alterLane(Lane& lane, uint32_t seed);   // shuffles the existing steps into new places

std::string bankToString(const Bank& bank);
bool bankFromString(const std::string& text, Bank& bank);

// Standard MIDI file of one pattern, `bars` 4/4 bars long.
std::vector<uint8_t> exportMidiFile(const Bank& bank, int pattern, const Settings& s, int bars, double bpm, int channel);

} // namespace dl
