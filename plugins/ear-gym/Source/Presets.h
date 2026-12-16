#pragma once
#include <vector>

namespace eargym
{
// exercise 0..4 (Intervals, Chords, EQ Frequency, Compression, Timing); source 0 built-in, 1 input audio;
// direction 0 ascending, 1 descending, 2 harmonic, 3 random.
struct Preset { const char* name; const char* category; int exercise, level; bool autoLevel; int source, direction; float volumeDb; bool autoplay; };

inline const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        { "Init: Intervals (auto)",       "Start",     0, 1, true,  0, 0, -6.f, true },
        { "Warm-up: Perfect Intervals",   "Intervals", 0, 1, false, 0, 0, -6.f, true },
        { "Intervals: Up and Down",       "Intervals", 0, 2, false, 0, 3, -6.f, true },
        { "Intervals: Harmonic Only",     "Intervals", 0, 3, false, 0, 2, -6.f, true },
        { "Intervals: Full Set",          "Intervals", 0, 5, false, 0, 3, -6.f, true },
        { "Chords: Major or Minor",       "Chords",    1, 1, false, 0, 0, -6.f, true },
        { "Chords: Triads",               "Chords",    1, 3, false, 0, 0, -6.f, true },
        { "Chords: Sevenths",             "Chords",    1, 4, false, 0, 0, -6.f, true },
        { "Chords: Everything + Inversions", "Chords", 1, 5, false, 0, 0, -6.f, true },
        { "EQ: Find the Boost (noise)",   "EQ",        2, 1, false, 0, 0, -12.f, true },
        { "EQ: Octave Bands",             "EQ",        2, 3, false, 0, 0, -12.f, true },
        { "EQ: Subtle Moves",             "EQ",        2, 5, false, 0, 0, -12.f, true },
        { "EQ: On My Own Track",          "EQ",        2, 2, true,  1, 0, 0.f,   true },
        { "Comp: None or Heavy",          "Compression", 3, 1, false, 0, 0, -6.f, true },
        { "Comp: Light to Heavy",         "Compression", 3, 3, false, 0, 0, -6.f, true },
        { "Comp: On My Drum Bus",         "Compression", 3, 2, true,  1, 0, 0.f,  true },
        { "Timing: Obvious",              "Timing",    4, 1, false, 0, 0, -6.f, true },
        { "Timing: Groove Check",         "Timing",    4, 3, false, 0, 0, -6.f, true },
        { "Timing: Tight Pocket",         "Timing",    4, 5, false, 0, 0, -6.f, true },
        { "Daily Workout: Intervals",     "Workout",   0, 1, true,  0, 3, -6.f, true },
        { "Daily Workout: Chords",        "Workout",   1, 1, true,  0, 0, -6.f, true },
        { "Daily Workout: EQ",            "Workout",   2, 1, true,  0, 0, -12.f, true },
        { "Daily Workout: Compression",   "Workout",   3, 1, true,  0, 0, -6.f, true },
        { "Daily Workout: Timing",        "Workout",   4, 1, true,  0, 0, -6.f, true },
    };
    return p;
}
}
