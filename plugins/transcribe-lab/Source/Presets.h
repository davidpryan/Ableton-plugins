#pragma once
#include <vector>

namespace tl
{
// Focus: 0 Full Mix, 1 Bass, 2 Low Mids, 3 Vocal and Mids, 4 Highs, 5 Center Only, 6 Remove Center, 7 Left, 8 Right.
// Snap: 0 Off, 1 Beat, 2 Bar.
struct Preset
{
    const char* name; const char* category;
    float speed; int pitch; float fine; int focus; bool loop; int snap; bool ramp; float rampStep, rampTarget; bool click; bool a440;
};

inline const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        { "Init: Normal Speed",              "Start",   100, 0,  0, 0, false, 1, false, 2, 100, false, false },
        { "Slow: 75%",                       "Slow",     75, 0,  0, 0, true,  1, false, 2, 100, false, false },
        { "Slow: Half Speed",                "Slow",     50, 0,  0, 0, true,  1, false, 2, 100, false, false },
        { "Slow: 25% Note by Note",          "Slow",     25, 0,  0, 0, true,  1, false, 2, 100, false, false },
        { "Solo: 60% Mid Focus",             "Guitar",   60, 0,  0, 3, true,  1, false, 2, 100, false, false },
        { "Guitar: Eb Tuning to Standard",   "Guitar",  100, 1,  0, 0, false, 1, false, 2, 100, false, false },
        { "Guitar: D Tuning to Standard",    "Guitar",  100, 2,  0, 0, false, 1, false, 2, 100, false, false },
        { "Guitar: Capo 2 to Open Shapes",   "Guitar",  100, -2, 0, 0, false, 1, false, 2, 100, false, false },
        { "Bass: Octave Up",                 "Bass",    100, 12, 0, 1, false, 1, false, 2, 100, false, false },
        { "Bass: Half Speed, Octave Up",     "Bass",     50, 12, 0, 1, true,  1, false, 2, 100, false, false },
        { "Bass: Low Focus 70%",             "Bass",     70, 0,  0, 1, true,  2, false, 2, 100, false, false },
        { "Vocal: Center Only 80%",          "Vocal",    80, 0,  0, 5, true,  1, false, 2, 100, false, false },
        { "Vocal: Melody at 60%",            "Vocal",    60, 0,  0, 3, true,  1, false, 2, 100, false, false },
        { "Karaoke: Remove Center",          "Vocal",   100, 0,  0, 6, false, 1, false, 2, 100, false, false },
        { "Keys: Low Mids, Half Speed",      "Keys",     50, 0,  0, 2, true,  2, false, 2, 100, false, false },
        { "Drums: Half Speed with Click",    "Drums",    50, 0,  0, 4, true,  2, false, 2, 100, true,  false },
        { "Drums: Groove at 75% with Click", "Drums",    75, 0,  0, 0, true,  2, false, 2, 100, true,  false },
        { "Speed Trainer: 50 to 100%",       "Trainer",  50, 0,  0, 0, true,  2, true,  5, 100, false, false },
        { "Speed Trainer: 60 to 100%",       "Trainer",  60, 0,  0, 0, true,  2, true,  4, 100, false, false },
        { "Speed Trainer: 80 to 110%",       "Trainer",  80, 0,  0, 0, true,  2, true,  2, 110, false, false },
        { "Speed Trainer: Solo 70 to 100%",  "Trainer",  70, 0,  0, 3, true,  1, true,  3, 100, true,  false },
        { "Tuning: Match A440",              "Tuning",  100, 0,  0, 0, false, 1, false, 2, 100, false, true },
        { "Tuning: A440 at Half Speed",      "Tuning",   50, 0,  0, 0, true,  1, false, 2, 100, false, true },
        { "Chords: Loop 2 Bars",             "Chords",  100, 0,  0, 0, true,  2, false, 2, 100, false, false },
        { "Chords: 80% Low Mids",            "Chords",   80, 0,  0, 2, true,  2, false, 2, 100, false, false },
        { "Ear: Left Channel",               "Ear",     100, 0,  0, 7, false, 1, false, 2, 100, false, false },
        { "Ear: Right Channel",              "Ear",     100, 0,  0, 8, false, 1, false, 2, 100, false, false },
    };
    return p;
}
}
