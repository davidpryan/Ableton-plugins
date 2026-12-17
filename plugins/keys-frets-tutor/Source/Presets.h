#pragma once
#include <vector>

namespace kft
{
// tab 0 Circle, 1 Scales, 2 Sight-Reading, 3 Fretboard; quiz false = Explore; clef 0 treble, 1 bass, 2 grand;
// dir 0 up, 1 down, 2 up and down; tuning index into kft::tunings(); key 0..11 (C..B); scale index into kft::scales().
struct Preset { const char* name; const char* category; int tab; bool quiz; int level; bool autoLevel; int key, scale, clef, dir, tuning; bool strict; };

inline const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        { "Init: Scale Practice (auto)",     "Start",        1, true,  1, true,  0, 0, 0, 0, 0, false },
        { "Circle: Relative Minors",         "Circle",       0, true,  1, false, 0, 0, 0, 0, 0, false },
        { "Circle: Fifths and Fourths",      "Circle",       0, true,  2, false, 0, 0, 0, 0, 0, false },
        { "Circle: Key Signatures",          "Circle",       0, true,  3, false, 0, 0, 0, 0, 0, false },
        { "Circle: Every Key",               "Circle",       0, true,  5, false, 0, 0, 0, 0, 0, false },
        { "Circle: Explore",                 "Circle",       0, false, 1, true,  7, 0, 0, 0, 0, false },
        { "Scales: Three Easy Majors",       "Scales",       1, true,  1, false, 0, 0, 0, 0, 0, false },
        { "Scales: All Major Keys",          "Scales",       1, true,  2, false, 0, 0, 0, 0, 0, false },
        { "Scales: Minor and Pentatonic",    "Scales",       1, true,  3, false, 0, 0, 0, 0, 0, false },
        { "Scales: Harmonic, Melodic, Blues", "Scales",      1, true,  4, false, 0, 0, 0, 2, 0, false },
        { "Scales: Everything, Up and Down", "Scales",       1, true,  5, false, 0, 0, 0, 2, 0, true },
        { "Explore: D Dorian",               "Modes",        1, false, 1, true,  2, 1, 0, 0, 0, false },
        { "Explore: E Phrygian",             "Modes",        1, false, 1, true,  4, 2, 0, 0, 0, false },
        { "Explore: F Lydian",               "Modes",        1, false, 1, true,  5, 3, 0, 0, 0, false },
        { "Explore: G Mixolydian",           "Modes",        1, false, 1, true,  7, 4, 0, 0, 0, false },
        { "Explore: B Locrian",              "Modes",        1, false, 1, true,  11, 6, 0, 0, 0, false },
        { "Explore: A Minor Pentatonic",     "Modes",        1, false, 1, true,  9, 11, 0, 0, 0, false },
        { "Explore: E Phrygian Dominant",    "Modes",        1, false, 1, true,  4, 9, 0, 0, 0, false },
        { "Sight-Read: Treble Basics",       "Sight-Reading", 2, true, 1, false, 0, 0, 0, 0, 0, false },
        { "Sight-Read: Bass Basics",         "Sight-Reading", 2, true, 1, false, 0, 0, 1, 0, 0, false },
        { "Sight-Read: Ledger Lines",        "Sight-Reading", 2, true, 2, false, 0, 0, 2, 0, 0, false },
        { "Sight-Read: Key Signatures",      "Sight-Reading", 2, true, 4, false, 0, 0, 2, 0, 0, true },
        { "Sight-Read: Live Staff",          "Sight-Reading", 2, false, 1, true, 0, 0, 2, 0, 0, false },
        { "Fretboard: Natural Notes",        "Fretboard",    3, true,  1, false, 0, 0, 0, 0, 0, false },
        { "Fretboard: Every String",         "Fretboard",    3, true,  3, false, 0, 0, 0, 0, 0, false },
        { "Fretboard: Name the Dot",         "Fretboard",    3, true,  5, false, 0, 0, 0, 0, 0, false },
        { "Fretboard: Bass Guitar",          "Fretboard",    3, true,  3, true,  0, 0, 1, 0, 4, false },
        { "Fretboard: Ukulele",              "Fretboard",    3, true,  3, true,  0, 0, 0, 0, 5, false },
        { "Fretboard: Drop D Pentatonic",    "Fretboard",    3, false, 1, true,  2, 11, 0, 0, 1, false },
        { "Daily Workout: Circle",           "Workout",      0, true,  1, true,  0, 0, 0, 0, 0, false },
        { "Daily Workout: Scales",           "Workout",      1, true,  1, true,  0, 0, 0, 0, 0, false },
        { "Daily Workout: Sight-Reading",    "Workout",      2, true,  1, true,  0, 0, 2, 0, 0, false },
        { "Daily Workout: Fretboard",        "Workout",      3, true,  1, true,  0, 0, 0, 0, 0, false },
    };
    return p;
}
}
