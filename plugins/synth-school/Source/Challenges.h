#pragma once
// Sound-matching challenges: hear a target patch, rebuild it by ear, and get scored (see Matcher.h).
#include "Params.h"

namespace ss
{
struct Challenge
{
    const char* name;
    const char* brief;     // a description in words, for people who want a nudge
    int difficulty;        // 1..3
    int note;
    Overrides target;
};

inline const std::vector<Challenge>& getChallenges()
{
    static const std::vector<Challenge> C = {
        { "Warm sub", "A smooth, pure low tone with no buzz.", 1, 36,
          { { "o1wave", 0 }, { "ampr", 120 } } },
        { "Buzzy square lead", "A hollow, reedy lead that holds steady.", 1, 60,
          { { "o1wave", 3 }, { "o1pw", 0.5f }, { "cutoff", 3500 }, { "res", 0.15f } } },
        { "Soft organ", "Two sines an octave apart, with a little weight underneath.", 1, 52,
          { { "o1wave", 0 }, { "o2wave", 0 }, { "o2oct", 1 }, { "mix", 0.6f }, { "sub", 0.3f }, { "ampr", 60 } } },
        { "Short pluck", "Bright at the start, then dark, then gone: a filter and amp pluck.", 2, 60,
          { { "o1wave", 2 }, { "cutoff", 1200 }, { "envamt", 3 }, { "fltd", 180 }, { "flts", 0 }, { "amps", 0 }, { "ampd", 260 } } },
        { "Thin pulse stab", "A narrow pulse that stabs and drops away.", 2, 64,
          { { "o1wave", 3 }, { "o1pw", 0.15f }, { "cutoff", 6000 }, { "amps", 0 }, { "ampd", 180 } } },
        { "Slow pad", "Two detuned saws that fade in and fade out slowly.", 2, 57,
          { { "o2detune", 12 }, { "mix", 0.8f }, { "ampa", 700 }, { "ampr", 1200 }, { "cutoff", 1800 } } },
        { "Telephone", "A narrow, honky slice of the spectrum with a little hiss.", 2, 60,
          { { "ftype", 2 }, { "cutoff", 1200 }, { "res", 0.5f }, { "noise", 0.15f } } },
        { "Wobble bass", "A low saw with a slow filter wobble underneath.", 3, 40,
          { { "o1oct", -1 }, { "sub", 0.5f }, { "cutoff", 500 }, { "res", 0.5f }, { "lfodest", 1 }, { "lfodepth", 0.8f }, { "lforate", 2.f }, { "mono", 1 } } },
        { "Resonant zap", "A sharp, squealing filter sweep that decays quickly.", 3, 48,
          { { "cutoff", 400 }, { "res", 0.8f }, { "envamt", 5 }, { "fltd", 120 }, { "flts", 0 }, { "amps", 0 }, { "ampd", 300 } } },
        { "Tremolo strings", "Detuned saws with a slow swell and a fast pulsing volume.", 3, 55,
          { { "o2detune", 8 }, { "mix", 0.9f }, { "ampa", 250 }, { "cutoff", 3500 }, { "lfodest", 2 }, { "lfodepth", 0.7f }, { "lforate", 6 } } },
    };
    return C;
}
} // namespace ss
