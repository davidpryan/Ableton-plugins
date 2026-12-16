#pragma once
#include <vector>

namespace vsl
{
// mode: 0 Slice (keys C1 upward = slices), 1 Chromatic (selected slice across the keyboard, root = original pitch)
struct FactoryPreset
{
    const char* name;
    const char* category;
    int mode;
    int root;
    float tune, fine;          // semitones, cents
    bool lock;                 // formant lock
    float formant;             // semitones
    float attack, decay, sustain, release;   // seconds, level
    float glide;               // ms (mono only)
    bool mono, reverse, oneShot;
    float velocity;            // 0..1
    float gain;                // dB
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> p = {
        // name, category, mode, root, tune, fine, lock, formant, A, D, S, R, glide, mono, reverse, oneShot, vel, gain
        { "Init",                 "Utility",   0, 60,   0.f,  0.f, true,  0.f, 0.002f, 0.20f, 1.0f, 0.05f,   0.f, false, false, true,  0.7f,  0.f },

        // slice playing
        { "Clean Chops",          "Chops",     0, 60,   0.f,  0.f, true,  0.f, 0.001f, 0.20f, 1.0f, 0.03f,   0.f, false, false, true,  0.5f,  0.f },
        { "Gated Chops",          "Chops",     0, 60,   0.f,  0.f, true,  0.f, 0.001f, 0.20f, 1.0f, 0.06f,   0.f, false, false, false, 0.6f,  0.f },
        { "Tight Staccato",       "Chops",     0, 60,   0.f,  0.f, true,  0.f, 0.001f, 0.12f, 0.0f, 0.02f,   0.f, false, false, false, 0.6f, -1.f },
        { "Soft Swells",          "Chops",     0, 60,   0.f,  0.f, true,  0.f, 0.090f, 0.50f, 1.0f, 0.35f,   0.f, false, false, false, 0.4f, -1.f },
        { "Reverse Chops",        "Chops",     0, 60,   0.f,  0.f, true,  0.f, 0.002f, 0.20f, 1.0f, 0.05f,   0.f, false, true,  true,  0.5f,  0.f },
        { "Reverse Swell Gate",   "Chops",     0, 60,   0.f,  0.f, true,  0.f, 0.030f, 0.40f, 1.0f, 0.25f,   0.f, false, true,  false, 0.4f, -1.f },
        { "Pitched Down Chops",   "Chops",     0, 60, -12.f,  0.f, true, -2.f, 0.002f, 0.20f, 1.0f, 0.05f,   0.f, false, false, true,  0.5f,  0.f },
        { "Pixie Chops",          "Chops",     0, 60,   7.f,  0.f, true,  3.f, 0.001f, 0.20f, 1.0f, 0.04f,   0.f, false, false, true,  0.5f, -1.f },

        // chromatic playing
        { "Chromatic Natural",    "Chromatic", 1, 60,   0.f,  0.f, true,  0.f, 0.004f, 0.30f, 1.0f, 0.12f,   0.f, false, false, false, 0.6f,  0.f },
        { "Choir Pad",            "Chromatic", 1, 60,   0.f,  0.f, true,  0.f, 0.150f, 0.60f, 1.0f, 0.80f,   0.f, false, false, false, 0.3f, -2.f },
        { "Octave Ghost",         "Chromatic", 1, 60, -12.f,  6.f, true, -3.f, 0.050f, 0.50f, 0.9f, 0.60f,   0.f, false, false, false, 0.4f, -1.f },
        { "Glide Lead",           "Chromatic", 1, 60,   0.f,  0.f, true,  0.f, 0.010f, 0.30f, 1.0f, 0.15f, 120.f, true,  false, false, 0.5f,  0.f },
        { "Mono Slide Bass",      "Chromatic", 1, 48, -12.f,  0.f, true, -4.f, 0.005f, 0.30f, 1.0f, 0.10f, 180.f, true,  false, false, 0.5f,  0.f },
        { "Formant Up Chipmunk",  "Chromatic", 1, 60,   0.f,  0.f, true,  7.f, 0.004f, 0.30f, 1.0f, 0.10f,   0.f, false, false, false, 0.6f, -1.f },
        { "Formant Down Giant",   "Chromatic", 1, 60,   0.f,  0.f, true, -8.f, 0.004f, 0.30f, 1.0f, 0.10f,   0.f, false, false, false, 0.6f,  0.f },
        { "Varispeed Tape",       "Chromatic", 1, 60,   0.f,  0.f, false, 0.f, 0.003f, 0.30f, 1.0f, 0.10f,   0.f, false, false, false, 0.6f,  0.f },
        { "Reverse Pad",          "Chromatic", 1, 60,   0.f,  0.f, true,  0.f, 0.200f, 0.60f, 1.0f, 0.90f,   0.f, false, true,  false, 0.3f, -2.f },
    };
    return p;
}
}
