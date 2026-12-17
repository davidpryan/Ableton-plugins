// Hat Roller - genre beat school (pure C++, NO JUCE includes; unit-testable with g++).
// Footwork, amapiano, dembow, Dilla swing, baile funk and phonk hat patterns, each with a four-step lesson.
#pragma once
#include <string>
#include "HatEngine.h"

namespace hat {

constexpr int kNumGenres = 6;
constexpr int kNumLessons = 4;

struct GenreInfo {
    const char* name;
    int   bpm;              // typical tempo
    const char* pattern;    // 16-step hat grid: '.' off, 'X' full, 'x' 0.75, 'g' ghost, '2'..'6' = ratchet burst
    int   rate;             // kRates index (2 = 1/16)
    int   feel;             // 0 straight 1 triplet 2 dotted
    float swing;            // 0..0.75
    float accent;           // 0..1
    float gate;
    float humanizeVel, humanizeTime;
};

const GenreInfo& genreInfo(int genre);                  // genre 0..kNumGenres-1
const char* lessonTitle(int genre, int step);           // step 0..kNumLessons-1
const char* lessonText(int genre, int step);

// The grid the lesson plays at `step`: the pattern is built up from the downbeats (step 0) to the full groove (last step).
std::string lessonGrid(int genre, int step);

// Parses a grid string (same notation as the factory presets) into Settings' custom grid.
void applyGrid(Settings& s, const char* grid);
// Settings for a genre at a lesson step (pattern = Custom, rate/swing/etc. from the genre, grid from the lesson).
Settings genreSettings(int genre, int step);

} // namespace hat
