// Drum Terrain engine: four drum parts read from a two-dimensional map. JUCE-free and allocation-free on
// the audio path. Playback is a pure function of (settings, song position), so loops replay identically.
#pragma once
#include <array>
#include <cstdint>
#include <vector>

namespace dt {

constexpr int kParts = 4;          // kick, snare, hat, percussion
constexpr int kOutputs = 8;        // 0..3 main hits, 4..7 the matching echo (in-between) hits
constexpr int kMaps = 4, kMaxLength = 64, kNumRates = 7, kDefaultRate = 3;

double rateBeats(int rate);        // length of one step in quarter notes
const char* rateName(int rate);
const char* mapName(int map);
const char* mapBlurb(int map);
const char* partName(int part);

struct Part {
    float density = 0.5f;          // 0..1, 0 is silent
    float accent = 0.5f;           // 0..1, spread between strong and weak hits
    float random = 0.f;            // 0..1
    float echo = 0.f;              // 0..1 velocity of the in-between notes, 0 is off
    bool mute = false, locked = false;
    float lockX = 0.5f, lockY = 0.5f;
};

struct Settings {
    int map = 0;
    float x = 0.5f, y = 0.5f;
    std::array<Part, kParts> parts {};
    std::array<int, kOutputs> notes { 36, 38, 42, 39, 41, 37, 46, 45 };
    int rate = kDefaultRate;
    int length = kMaxLength;       // steps before the beat restarts
    float swing = 0.5f;            // 0.5 (straight) .. 0.75
    float gate = 0.5f;             // fraction of a step
    uint32_t seed = 1;
    long long resetTick = 0;       // step on which the beat last restarted
};

struct Hit {
    double time = 0.0, length = 0.0;   // quarter notes from song start
    int output = 0, note = 36, velocity = 100;
};

// Blended weight (0..9) of one step of the 16-step bar at a map position.
float weightAt(int map, int part, float x, float y, int step);

// Velocity (1..127) if the part hits on this absolute step, else 0.
int partVelocity(const Settings& s, int part, long long tick);
// Velocity if the part's echo plays on this absolute step, else 0.
int echoVelocity(const Settings& s, int part, long long tick);

// Writes every hit with start <= time < end into out (at most maxOut). Returns the count, in time order.
int collectHits(const Settings& s, double start, double end, Hit* out, int maxOut);

// Standard MIDI file, `bars` 4/4 bars long.
std::vector<uint8_t> exportMidiFile(const Settings& s, int bars, double bpm, int channel);

} // namespace dt
