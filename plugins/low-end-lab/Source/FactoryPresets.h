#pragma once
#include <vector>

namespace lowend
{
// monoFreq 20..300 Hz, monoAmt 0..1, harmFreq 30..200 Hz, harmDrive 0..1, harmMix 0..1, harmTone 500..8000 Hz,
// harmType 0 even / 1 odd / 2 both, rumbleMix 0..1, rumbleDecay 0.3..8 s, rumbleFreq 40..250 Hz, rumbleDuck 0..1, output dB.
struct FactoryPreset { const char* name; const char* category; float monoFreq, monoAmt, harmFreq, harmDrive, harmMix, harmTone; int harmType; float rumbleMix, rumbleDecay, rumbleFreq, rumbleDuck, output; };

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
        { "Init",              "Utility",   120.f, 1.0f,  80.f, 0.5f, 0.00f, 3000.f, 2, 0.00f, 2.5f, 100.f, 0.6f,  0.f },
        { "Mono Below 120",    "Mono",      120.f, 1.0f,  80.f, 0.5f, 0.00f, 3000.f, 2, 0.00f, 2.5f, 100.f, 0.6f,  0.f },
        { "Mono Below 80",     "Mono",       80.f, 1.0f,  80.f, 0.5f, 0.00f, 3000.f, 2, 0.00f, 2.5f, 100.f, 0.6f,  0.f },
        { "Club Safe",         "Mono",      150.f, 1.0f,  80.f, 0.5f, 0.00f, 3000.f, 2, 0.00f, 2.5f, 100.f, 0.6f,  0.f },
        { "Vinyl Safe",        "Mono",      250.f, 1.0f,  80.f, 0.5f, 0.00f, 3000.f, 2, 0.00f, 2.5f, 100.f, 0.6f,  0.f },
        { "Half Mono",         "Mono",      120.f, 0.5f,  80.f, 0.5f, 0.00f, 3000.f, 2, 0.00f, 2.5f, 100.f, 0.6f,  0.f },
        { "Sub Tighten",       "Mono",       60.f, 1.0f,  50.f, 0.3f, 0.10f, 1500.f, 0, 0.00f, 2.5f, 100.f, 0.6f,  0.f },
        { "808 Presence",      "Harmonics",  90.f, 1.0f,  60.f, 0.6f, 0.45f, 2500.f, 2, 0.00f, 2.5f, 100.f, 0.6f, -1.f },
        { "Sub on Small Speakers", "Harmonics", 100.f, 1.0f, 50.f, 0.7f, 0.60f, 2000.f, 0, 0.00f, 2.5f, 100.f, 0.6f, -2.f },
        { "Tube Warmth",       "Harmonics", 100.f, 1.0f,  80.f, 0.4f, 0.35f, 3500.f, 0, 0.00f, 2.5f, 100.f, 0.6f,  0.f },
        { "Tape Bloom",        "Harmonics", 100.f, 1.0f,  90.f, 0.5f, 0.30f, 1800.f, 1, 0.00f, 2.5f, 100.f, 0.6f,  0.f },
        { "Growl",             "Harmonics", 110.f, 1.0f, 100.f, 0.9f, 0.70f, 5000.f, 2, 0.00f, 2.5f, 100.f, 0.6f, -3.f },
        { "Gentle Octave",     "Harmonics", 100.f, 1.0f,  70.f, 0.2f, 0.25f, 1200.f, 0, 0.00f, 2.5f, 100.f, 0.6f,  0.f },
        { "Techno Rumble",     "Rumble",    120.f, 1.0f,  80.f, 0.5f, 0.00f, 3000.f, 2, 0.55f, 2.5f, 100.f, 0.75f, 0.f },
        { "Dark Rumble",       "Rumble",    120.f, 1.0f,  80.f, 0.5f, 0.00f, 3000.f, 2, 0.65f, 3.5f,  70.f, 0.8f, -1.f },
        { "Hard Techno Rumble","Rumble",    120.f, 1.0f,  80.f, 0.5f, 0.10f, 3000.f, 2, 0.70f, 1.6f, 140.f, 0.9f, -1.f },
        { "Long Tunnel",       "Rumble",    120.f, 1.0f,  80.f, 0.5f, 0.00f, 3000.f, 2, 0.60f, 6.5f,  90.f, 0.7f, -1.f },
        { "Rolling Rumble",    "Rumble",    120.f, 1.0f,  80.f, 0.5f, 0.00f, 3000.f, 2, 0.60f, 1.0f, 110.f, 1.0f,  0.f },
        { "Kick Bus Club",     "Combo",     130.f, 1.0f,  60.f, 0.5f, 0.35f, 2500.f, 2, 0.30f, 1.8f, 100.f, 0.8f,  0.f },
        { "Bass Bus Wide Top", "Combo",     110.f, 1.0f,  80.f, 0.6f, 0.40f, 3500.f, 2, 0.00f, 2.5f, 100.f, 0.6f, -1.f },
        { "Drill 808 Master",  "Combo",      90.f, 1.0f,  55.f, 0.7f, 0.50f, 2200.f, 2, 0.15f, 1.2f,  80.f, 0.9f, -2.f },
    };
    return presets;
}
}
