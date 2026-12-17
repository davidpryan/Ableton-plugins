#pragma once
#include <vector>

namespace tw
{
// draw: the nine drawbars (16', 5 1/3', 8', 4', 2 2/3', 2', 1 3/5', 1 1/3', 1'), each 0..8.
// perc: 0 off, 1 second harmonic, 2 third harmonic. vib: 0 off, 1-3 = V1-V3, 4-6 = C1-C3.
// speed: 0 stop, 1 slow, 2 fast.
struct FactoryPreset
{
    const char* name; const char* category;
    int draw[9]; int perc; bool percSlow, percSoft; int vib; float click, drive;
    bool rotary; int speed; float width, rotMix, output;
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
        { "Init",              "Utility", { 8,8,8,0,0,0,0,0,0 }, 0, false, false, 0, 0.30f, 0.15f, false, 1, 0.7f, 1.0f,  0.0f },
        { "Full Organ",        "Classic", { 8,8,8,8,8,8,8,8,8 }, 0, false, false, 4, 0.30f, 0.30f, true,  1, 0.7f, 1.0f, -4.0f },
        { "Jimmy Smith",       "Jazz",    { 8,8,8,0,0,0,0,0,8 }, 2, false, false, 6, 0.40f, 0.35f, true,  2, 0.8f, 1.0f, -2.0f },
        { "Green Onions",      "Soul",    { 8,8,8,0,0,0,0,0,0 }, 0, false, false, 4, 0.35f, 0.30f, true,  1, 0.7f, 1.0f,  0.0f },
        { "Gospel Shout",      "Gospel",  { 8,8,8,8,0,0,0,0,0 }, 2, true,  false, 5, 0.35f, 0.45f, true,  2, 0.8f, 1.0f, -2.0f },
        { "Whiter Shade",      "Rock",    { 8,8,8,6,0,0,0,0,0 }, 0, false, false, 6, 0.25f, 0.30f, true,  1, 0.7f, 1.0f, -1.0f },
        { "Deep Purple Roar",  "Rock",    { 8,8,8,8,0,0,0,0,0 }, 0, false, false, 1, 0.30f, 0.80f, true,  2, 0.8f, 0.9f, -6.0f },
        { "Booker Blues",      "Soul",    { 8,8,6,0,0,0,0,0,0 }, 2, false, true,  4, 0.30f, 0.40f, true,  1, 0.7f, 1.0f, -1.0f },
        { "Reggae Bubble",     "Reggae",  { 8,8,6,0,0,0,0,0,0 }, 2, false, true,  0, 0.50f, 0.30f, true,  1, 0.6f, 0.8f,  0.0f },
        { "Smooth Jazz Pad",   "Jazz",    { 8,0,8,0,0,0,0,0,0 }, 0, false, false, 5, 0.15f, 0.10f, true,  1, 0.9f, 1.0f,  0.0f },
        { "Church Flute",      "Church",  { 0,0,8,0,0,0,0,0,0 }, 0, false, false, 0, 0.10f, 0.00f, false, 1, 0.7f, 1.0f,  0.0f },
        { "Principal Chorus",  "Church",  { 0,0,8,8,0,8,0,0,0 }, 0, false, false, 0, 0.10f, 0.05f, false, 1, 0.7f, 1.0f, -1.0f },
        { "Cathedral",         "Church",  { 8,4,8,6,4,6,2,2,4 }, 0, false, false, 0, 0.10f, 0.05f, true,  1, 1.0f, 0.5f, -3.0f },
        { "Clavinet-ish Perc", "Funk",    { 0,0,8,0,0,0,0,0,0 }, 1, false, false, 0, 0.60f, 0.40f, true,  2, 0.6f, 0.7f,  0.0f },
        { "Bright Lead",       "Lead",    { 0,0,8,8,0,8,0,0,8 }, 2, false, false, 5, 0.30f, 0.50f, true,  2, 0.7f, 1.0f, -3.0f },
        { "Mellow Lead",       "Lead",    { 0,0,8,4,0,0,0,0,0 }, 2, true,  true,  4, 0.20f, 0.20f, true,  1, 0.7f, 1.0f,  0.0f },
        { "Bass Pedal Feel",   "Bass",    { 8,0,6,0,0,0,0,0,0 }, 0, false, false, 0, 0.20f, 0.40f, false, 1, 0.5f, 1.0f,  0.0f },
        { "Stopped Rotor",     "Utility", { 8,8,8,0,0,0,0,0,0 }, 0, false, false, 0, 0.30f, 0.30f, true,  0, 0.7f, 1.0f,  0.0f },
        { "Dirty Drive",       "Rock",    { 8,6,8,4,0,0,0,0,0 }, 0, false, false, 2, 0.40f, 1.00f, true,  2, 0.8f, 0.8f, -8.0f },
        { "Dreamy Slow",       "Ambient", { 8,0,8,0,4,0,0,0,0 }, 0, false, false, 6, 0.10f, 0.20f, true,  1, 1.0f, 1.0f, -1.0f },
        { "Hollow Reed",       "Lead",    { 0,0,8,0,8,0,8,0,0 }, 0, false, false, 1, 0.25f, 0.30f, true,  1, 0.7f, 1.0f, -2.0f },
        { "Soft Perc Comp",    "Jazz",    { 6,6,8,0,0,0,0,0,0 }, 1, false, true,  4, 0.30f, 0.25f, true,  1, 0.7f, 1.0f,  0.0f },
    };
    return presets;
}
}
