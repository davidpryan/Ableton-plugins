#pragma once
#include <vector>

namespace ri
{
// mode: 0 Riser, 1 Downlifter, 2 Impact, 3 Braam, 4 Build-up.
// bars index: 0 1 beat, 1 2 beats, 2 1 bar, 3 2 bars, 4 4 bars, 5 8 bars.
struct FactoryPreset
{
    const char* name; const char* category;
    int mode; bool sync; int bars; float length;
    float tension, curve, tone, noise, cutLo, cutHi, reso, width, drive, detune, sub, decay, revMix, revSize, input, output;
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    //                 name                category     mode sync bars len  tens curve tone noise cutLo cutHi  reso wid  drv  det  sub  decay rvMx rvSz inp  out
    static const std::vector<FactoryPreset> presets = {
        { "Init",              "Utility",   0, false, 3, 4.0f, 0.5f, 2.0f, 0.5f, 0.8f, 200.f, 12000.f, 0.30f, 0.7f, 0.2f, 0.3f, 0.5f, 2.5f, 0.15f, 0.5f, 1.0f, 0.0f },
        { "Classic Noise Riser","Riser",    0, true,  3, 4.0f, 0.2f, 2.0f, 0.1f, 1.0f, 300.f, 14000.f, 0.35f, 0.8f, 0.1f, 0.3f, 0.5f, 2.5f, 0.15f, 0.5f, 1.0f, 0.0f },
        { "Pitched Climb",     "Riser",     0, true,  3, 4.0f, 0.9f, 2.0f, 0.8f, 0.5f, 400.f, 12000.f, 0.25f, 0.7f, 0.1f, 0.4f, 0.5f, 2.5f, 0.20f, 0.5f, 1.0f, 0.0f },
        { "Late Explosion",    "Riser",     0, true,  4, 8.0f, 0.5f, 3.6f, 0.4f, 0.9f, 250.f, 16000.f, 0.40f, 0.9f, 0.3f, 0.4f, 0.5f, 2.5f, 0.20f, 0.6f, 1.0f, -1.0f },
        { "Gentle Swell",      "Riser",     0, true,  3, 4.0f, 0.1f, 1.2f, 0.3f, 0.7f, 150.f, 6000.f,  0.15f, 0.9f, 0.0f, 0.3f, 0.5f, 2.5f, 0.35f, 0.7f, 1.0f, -2.0f },
        { "Siren Rise",        "Riser",     0, true,  3, 4.0f, 1.0f, 1.6f, 1.0f, 0.2f, 600.f, 9000.f,  0.55f, 0.5f, 0.3f, 0.1f, 0.5f, 2.5f, 0.10f, 0.4f, 1.0f, -2.0f },
        { "Tension Drone",     "Riser",     0, true,  5, 8.0f, 0.15f,2.4f, 0.9f, 0.4f, 120.f, 5000.f,  0.30f, 0.8f, 0.3f, 0.9f, 0.5f, 2.5f, 0.25f, 0.7f, 1.0f, -1.0f },
        { "Snare-Roll Sweep",  "Riser",     0, true,  2, 4.0f, 0.3f, 2.8f, 0.2f, 1.0f, 800.f, 18000.f, 0.20f, 0.6f, 0.4f, 0.2f, 0.5f, 2.5f, 0.10f, 0.4f, 1.0f, 0.0f },
        { "Dark Cinematic Rise","Riser",    0, true,  5, 8.0f, 0.35f,2.2f, 0.6f, 0.9f, 80.f,  7000.f,  0.45f, 1.0f, 0.4f, 0.6f, 0.5f, 2.5f, 0.35f, 0.9f, 1.0f, -2.0f },
        { "Bright Uplifter",   "Riser",     0, true,  3, 4.0f, 0.6f, 1.8f, 0.5f, 0.8f, 900.f, 18000.f, 0.20f, 0.9f, 0.1f, 0.3f, 0.5f, 2.5f, 0.20f, 0.5f, 1.0f, -1.0f },
        { "Sub Rise",          "Riser",     0, true,  4, 8.0f, 0.4f, 2.0f, 0.9f, 0.1f, 60.f,  1500.f,  0.20f, 0.3f, 0.2f, 0.1f, 0.5f, 2.5f, 0.05f, 0.3f, 1.0f, 0.0f },
        { "Filter Sweep FX",   "Riser",     0, true,  3, 4.0f, 0.0f, 1.5f, 0.0f, 0.0f, 100.f, 12000.f, 0.50f, 0.5f, 0.0f, 0.0f, 0.5f, 2.5f, 0.10f, 0.4f, 1.0f, 0.0f },
        { "Classic Downlifter","Downlifter",1, true,  2, 2.0f, 0.3f, 1.8f, 0.2f, 1.0f, 300.f, 14000.f, 0.30f, 0.8f, 0.1f, 0.3f, 0.5f, 2.5f, 0.15f, 0.5f, 1.0f, 0.0f },
        { "Pitch Dive",        "Downlifter",1, true,  3, 4.0f, 1.0f, 1.6f, 0.9f, 0.4f, 300.f, 10000.f, 0.30f, 0.7f, 0.2f, 0.4f, 0.5f, 2.5f, 0.20f, 0.5f, 1.0f, -1.0f },
        { "Fast Fall",         "Downlifter",1, true,  1, 2.0f, 0.5f, 1.4f, 0.3f, 0.8f, 400.f, 16000.f, 0.25f, 0.7f, 0.2f, 0.3f, 0.5f, 2.5f, 0.10f, 0.4f, 1.0f, 0.0f },
        { "Long Exhale",       "Downlifter",1, true,  5, 8.0f, 0.2f, 2.0f, 0.2f, 1.0f, 150.f, 9000.f,  0.20f, 1.0f, 0.1f, 0.2f, 0.5f, 2.5f, 0.35f, 0.8f, 1.0f, -1.0f },
        { "Dark Drain",        "Downlifter",1, true,  4, 8.0f, 0.6f, 2.4f, 0.7f, 0.7f, 70.f,  6000.f,  0.50f, 0.8f, 0.4f, 0.5f, 0.5f, 2.5f, 0.30f, 0.8f, 1.0f, -2.0f },
        { "Reverse Whoosh",    "Downlifter",1, true,  1, 1.0f, 0.3f, 3.0f, 0.1f, 1.0f, 500.f, 18000.f, 0.15f, 0.9f, 0.0f, 0.2f, 0.5f, 2.5f, 0.15f, 0.5f, 1.0f, 0.0f },
        { "Kick Impact",       "Impact",    2, false,2, 2.0f, 0.3f, 2.0f, 0.2f, 0.6f, 150.f, 4000.f,  0.20f, 0.5f, 0.3f, 0.2f, 1.0f, 2.5f, 0.15f, 0.5f, 1.0f, 0.0f },
        { "Cinematic Boom",    "Impact",    2, false,2, 4.0f, 0.6f, 2.0f, 0.4f, 0.8f, 200.f, 9000.f,  0.25f, 0.9f, 0.3f, 0.3f, 1.0f, 2.5f, 0.30f, 0.8f, 1.0f, -1.0f },
        { "Trailer Hit",       "Impact",    2, false,2, 5.0f, 0.8f, 2.0f, 0.7f, 1.0f, 250.f, 14000.f, 0.30f, 1.0f, 0.5f, 0.5f, 1.0f, 2.5f, 0.40f, 0.9f, 1.0f, -2.0f },
        { "Short Thud",        "Impact",    2, false,2, 0.8f, 0.2f, 2.0f, 0.1f, 0.5f, 150.f, 3000.f,  0.20f, 0.4f, 0.2f, 0.1f, 1.0f, 2.5f, 0.05f, 0.3f, 1.0f, 0.0f },
        { "Sub Drop",          "Impact",    2, false,2, 3.0f, 0.5f, 2.0f, 0.0f, 0.2f, 120.f, 1500.f,  0.10f, 0.2f, 0.1f, 0.0f, 1.0f, 2.5f, 0.05f, 0.3f, 1.0f, 0.0f },
        { "Metal Slam",        "Impact",    2, false,2, 3.0f, 0.9f, 2.0f, 0.9f, 1.0f, 400.f, 18000.f, 0.50f, 0.8f, 0.7f, 0.9f, 0.7f, 2.5f, 0.25f, 0.7f, 1.0f, -2.0f },
        { "Hall Crash",        "Impact",    2, false,2, 6.0f, 0.4f, 2.0f, 0.3f, 1.0f, 300.f, 16000.f, 0.20f, 1.0f, 0.2f, 0.3f, 0.8f, 2.5f, 0.55f, 1.0f, 1.0f, -3.0f },
        { "Clean Braam",       "Braam",     3, false,2, 3.0f, 0.5f, 2.0f, 0.7f, 0.2f, 180.f, 5000.f,  0.30f, 0.8f, 0.3f, 0.4f, 0.6f, 2.5f, 0.25f, 0.7f, 1.0f, -2.0f },
        { "Inception Horn",    "Braam",     3, false,2, 4.0f, 0.5f, 2.0f, 1.0f, 0.1f, 200.f, 7000.f,  0.40f, 0.9f, 0.5f, 0.6f, 0.7f, 2.5f, 0.30f, 0.8f, 1.0f, -3.0f },
        { "Brass Stab",        "Braam",     3, false,2, 1.2f, 0.5f, 2.0f, 0.9f, 0.3f, 300.f, 9000.f,  0.35f, 0.6f, 0.4f, 0.3f, 0.3f, 2.5f, 0.15f, 0.5f, 1.0f, -2.0f },
        { "Dread Sub Braam",   "Braam",     3, false,2, 5.0f, 0.5f, 2.0f, 0.8f, 0.3f, 90.f,  3500.f,  0.45f, 0.7f, 0.5f, 0.8f, 1.0f, 2.5f, 0.25f, 0.8f, 1.0f, -3.0f },
        { "Distorted Siren",   "Braam",     3, false,2, 3.0f, 0.5f, 2.0f, 1.0f, 0.4f, 250.f, 11000.f, 0.55f, 0.9f, 0.9f, 0.7f, 0.5f, 2.5f, 0.20f, 0.6f, 1.0f, -4.0f },
        { "Wide Braam Pad",    "Braam",     3, false,2, 6.0f, 0.5f, 2.0f, 0.6f, 0.3f, 150.f, 4000.f,  0.25f, 1.0f, 0.2f, 0.9f, 0.6f, 2.5f, 0.45f, 0.9f, 1.0f, -2.0f },
        { "Four-Bar Build",    "Build-up",  4, true,  4, 8.0f, 0.5f, 2.4f, 0.4f, 0.9f, 250.f, 16000.f, 0.35f, 0.9f, 0.3f, 0.4f, 0.8f, 2.5f, 0.25f, 0.7f, 1.0f, -1.0f },
        { "Two-Bar Lift",      "Build-up",  4, true,  3, 4.0f, 0.4f, 2.0f, 0.3f, 1.0f, 300.f, 16000.f, 0.30f, 0.8f, 0.2f, 0.3f, 0.7f, 1.8f, 0.20f, 0.6f, 1.0f, -1.0f },
        { "Festival Drop",     "Build-up",  4, true,  4, 8.0f, 0.9f, 3.0f, 0.7f, 0.9f, 200.f, 18000.f, 0.45f, 1.0f, 0.4f, 0.5f, 1.0f, 3.5f, 0.30f, 0.8f, 1.0f, -2.0f },
        { "Cinematic Climax",  "Build-up",  4, true,  5, 8.0f, 0.6f, 2.6f, 0.8f, 0.9f, 100.f, 12000.f, 0.40f, 1.0f, 0.5f, 0.7f, 0.9f, 5.0f, 0.40f, 0.9f, 1.0f, -3.0f },
        { "Quick Pickup",      "Build-up",  4, true,  1, 2.0f, 0.3f, 2.0f, 0.2f, 1.0f, 400.f, 16000.f, 0.25f, 0.8f, 0.2f, 0.2f, 0.6f, 1.2f, 0.10f, 0.4f, 1.0f, 0.0f },
        { "Dub Build",         "Build-up",  4, true,  4, 8.0f, 0.3f, 2.2f, 0.2f, 0.9f, 150.f, 9000.f,  0.50f, 0.9f, 0.1f, 0.3f, 0.8f, 3.0f, 0.45f, 1.0f, 1.0f, -2.0f },
        { "Input Sweep Lift",  "FX",        0, true,  3, 4.0f, 0.0f, 2.0f, 0.0f, 0.0f, 100.f, 12000.f, 0.30f, 0.5f, 0.0f, 0.0f, 0.5f, 2.5f, 0.10f, 0.4f, 1.0f, 0.0f },
        { "Input Drop Filter", "FX",        1, true,  3, 4.0f, 0.0f, 2.0f, 0.0f, 0.0f, 100.f, 12000.f, 0.30f, 0.5f, 0.0f, 0.0f, 0.5f, 2.5f, 0.10f, 0.4f, 1.0f, 0.0f },
    };
    return presets;
}
}
