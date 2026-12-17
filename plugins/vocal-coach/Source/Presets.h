#pragma once
#include <vector>
#include "Engine/CoachCore.h"

namespace vocalcoach
{
// mode 0 Exercise, 1 Follow MIDI, 2 Free. `exercise` indexes vc::exercises().
struct Preset { const char* name; const char* category; int mode, exercise, root; float bpm, tolCents; bool octaveTol, guide, loop; };

inline const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        { "Init: Lip Trill Warm-up",       "Start",     0,  0, 55, 80.f,  35.f, true,  true,  false },
        { "Warm-up: Lip Trills",           "Warm-ups",  0,  0, 52, 72.f,  45.f, true,  true,  true  },
        { "Warm-up: Humming Scale",        "Warm-ups",  0,  1, 52, 72.f,  45.f, true,  true,  false },
        { "Warm-up: Siren Slides",         "Warm-ups",  0,  2, 50, 60.f,  60.f, true,  true,  false },
        { "Warm-up: Triad on Ah",          "Warm-ups",  0,  3, 52, 84.f,  40.f, true,  true,  false },
        { "Warm-up: Octave Jumps",         "Warm-ups",  0,  4, 50, 72.f,  45.f, true,  true,  false },
        { "Warm-up: Descending Sigh",      "Warm-ups",  0,  8, 55, 72.f,  45.f, true,  true,  false },
        { "Technique: Fifth Leaps",        "Technique", 0,  5, 52, 76.f,  30.f, true,  true,  false },
        { "Technique: Staccato Ha",        "Technique", 0,  6, 52, 96.f,  40.f, true,  true,  false },
        { "Technique: Long Tones",         "Technique", 0,  7, 55, 72.f,  25.f, true,  false, false },
        { "Sing-along: Major Scale",       "Sing-along", 0, 9, 55, 84.f,  35.f, true,  true,  false },
        { "Sing-along: Minor Scale",       "Sing-along", 0, 10, 55, 84.f, 35.f, true,  true,  false },
        { "Sing-along: Twinkle Twinkle",   "Sing-along", 0, 11, 57, 88.f, 35.f, true,  true,  false },
        { "Sing-along: Ode to Joy",        "Sing-along", 0, 12, 55, 96.f, 35.f, true,  true,  false },
        { "Sing-along: Row Row Row",       "Sing-along", 0, 13, 57, 100.f, 35.f, true, true,  false },
        { "Sing-along: Happy Birthday",    "Sing-along", 0, 14, 48, 92.f, 40.f, true,  true,  false },
        { "Challenge: Scale, Tight, No Guide", "Challenge", 0, 9, 55, 100.f, 20.f, false, false, false },
        { "Follow MIDI: Piano Roll Melody", "Follow",   1,  0, 55, 80.f,  35.f, true,  false, false },
        { "Free: Tuner and Range Finder",  "Free",      2,  0, 55, 80.f,  35.f, true,  false, false },
    };
    return p;
}
} // namespace vocalcoach
