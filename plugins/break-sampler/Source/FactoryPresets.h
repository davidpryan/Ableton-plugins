#pragma once
#include <vector>

namespace bsp
{
// Patterns assume the demo break cut into 16 even slices (0 kick, 1 hat, 2 snare, 5 and 6 kicks, 8 snare, 10 kick, 12 snare, 14 ghost snare, 15 open hat);
// with another sample the slice numbers simply wrap onto whatever slices exist.
struct FactoryPreset
{
    const char* name;
    const char* category;
    float bits, rate, filter, drive, noise, alias;   // sampler colour: bits, Hz, Hz, 0..1, dB, 0..1
    bool compand;
    float mix;
    float tune, length, decay;                       // semitones, 0..1, seconds (2 = off)
    int division;                                    // 0 = 1/8, 1 = 1/16, 2 = 1/32
    int steps;
    float swing;
    bool choke;
    const char* pattern;
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> p = {
        // name, category, bits, rate, filter, drive, noise, alias, compand, mix, tune, length, decay, div, steps, swing, choke, pattern
        { "Init Break",          "Utility", 16.f, 48000.f, 20000.f, 0.00f, -90.f, 0.0f, false, 1.f,  0.f, 1.0f, 2.0f, 1, 16, 0.00f, true,
          "0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15" },

        // classic 12-bit
        { "SP Original",         "12-bit",  12.f, 26040.f,  7500.f, 0.35f, -68.f, 0.75f, false, 1.f,  0.f, 1.0f, 2.0f, 1, 16, 0.00f, true,
          "0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15" },
        { "Dusty Boom Bap",      "12-bit",  12.f, 26040.f,  8200.f, 0.30f, -64.f, 0.70f, false, 1.f, -1.f, 0.9f, 2.0f, 1, 16, 0.18f, true,
          "0 . 2 . 4 5 . 7 8 . 10 . 12 . 14 15" },
        { "SP Swing",            "12-bit",  12.f, 26040.f,  8800.f, 0.30f, -68.f, 0.65f, false, 1.f,  0.f, 0.9f, 2.0f, 1, 16, 0.42f, true,
          "0 1 . 3 2 . 1 3 8 1 10 . 12 3 . 15" },
        { "MPC Companded Drive", "12-bit",  12.f, 40000.f, 14000.f, 0.45f, -66.f, 0.30f, true,  1.f,  0.f, 1.0f, 2.0f, 1, 16, 0.12f, true,
          "0 . 2 1 . 5 2 . 0 . 8 1 5 . 2 15" },
        { "S950 Warm Chops",     "12-bit",  12.f, 32000.f, 11500.f, 0.20f, -72.f, 0.40f, false, 1.f,  0.f, 0.8f, 0.45f, 1, 16, 0.10f, true,
          "0 . . 3 2 . 6 . 8 . 10 3 . . 14 ." },
        { "Late Night Lean",     "12-bit",  12.f, 22050.f,  5200.f, 0.40f, -62.f, 0.80f, false, 1.f, -2.f, 1.0f, 2.0f, 1, 16, 0.32f, true,
          "0 . . 1 . . 2 . . 1 10 . 12 . . ." },

        // chopped and rolled
        { "Tight Chops",         "Chops",   12.f, 26040.f,  9000.f, 0.25f, -70.f, 0.60f, false, 1.f,  0.f, 0.55f, 0.30f, 1, 16, 0.08f, true,
          "0 . 2 . 5!x2 . 2 . 8 . 6 . 12!x2 . 14 15" },
        { "Stutter Step",        "Chops",   12.f, 26040.f,  8500.f, 0.30f, -68.f, 0.65f, false, 1.f,  0.f, 0.7f, 2.0f, 1, 16, 0.00f, true,
          "0x2 . 2 . 5x3 . 2x2 . 8 . 10x2 . 12x4 12x2 14 15x2" },
        { "Reverse Ghosts",      "Chops",   12.f, 26040.f,  7800.f, 0.25f, -66.f, 0.70f, false, 1.f,  0.f, 1.0f, 2.0f, 1, 16, 0.15f, true,
          "0 . 2r . 5 . 14r . 8 . 10 15r 12 . 2r ." },
        { "Half-Time Shuffle",   "Chops",   12.f, 26040.f,  8600.f, 0.30f, -68.f, 0.70f, false, 1.f,  0.f, 0.85f, 2.0f, 0, 8, 0.30f, true,
          "0 1 2 3 8 3 12 15" },
        { "Pitched Down Dust",   "Chops",   12.f, 20000.f,  4800.f, 0.35f, -60.f, 0.85f, false, 1.f, -5.f, 1.0f, 2.0f, 1, 16, 0.10f, true,
          "0 . 2 . 4 5 . 7 8 . 10 . 12 . 14 15" },
        { "Rolling Snare Fill",  "Chops",   12.f, 26040.f,  9500.f, 0.30f, -68.f, 0.60f, false, 1.f,  0.f, 0.6f, 0.25f, 2, 16, 0.00f, true,
          "0 . . . 2 . . . 0 . . . 12 12 12!x2 12x4" },
        { "Probability Break",   "Chops",   12.f, 26040.f,  8800.f, 0.25f, -68.f, 0.60f, false, 1.f,  0.f, 0.9f, 2.0f, 1, 16, 0.15f, true,
          "0 1%60 2 3%50 5 6%60 2%70 7%50 8 9%50 10 14%60 12 13%50 14%70 15%60" },
        { "Octave Stabs",        "Chops",   12.f, 26040.f, 10000.f, 0.30f, -68.f, 0.55f, false, 1.f,  0.f, 0.5f, 0.35f, 1, 16, 0.00f, true,
          "2 . 2p+12 . 2p+7 . 2 . 12 . 12p+12 . 12p-12 . 14 ." },

        // lo-fi / crush
        { "8-bit Mirage",        "Lo-Fi",    8.f, 16000.f,  6500.f, 0.30f, -58.f, 0.70f, false, 1.f,  0.f, 1.0f, 2.0f, 1, 16, 0.00f, true,
          "0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15" },
        { "Bitcrush Smash",      "Lo-Fi",    6.f, 11025.f,  5000.f, 0.55f, -54.f, 0.90f, false, 1.f,  0.f, 1.0f, 2.0f, 1, 16, 0.00f, true,
          "0 1 2 3 5 5 6 7 8 9 10 11 12 13 14 15" },
        { "Tape-ish Crunch",     "Lo-Fi",   10.f, 24000.f,  6200.f, 0.50f, -60.f, 0.65f, false, 0.8f, 0.f, 1.0f, 2.0f, 1, 16, 0.20f, true,
          "0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15" },
        { "Radio Crumble",       "Lo-Fi",    7.f, 13000.f,  3800.f, 0.45f, -52.f, 0.85f, true,  1.f, 0.f, 1.0f, 2.0f, 1, 16, 0.12f, true,
          "0 . 2 . 4 5 . 7 8 . 10 . 12 . 14 15" },

        // clean / tempo-fit
        { "Clean Chop Kit",      "Clean",   16.f, 48000.f, 20000.f, 0.00f, -90.f, 0.0f, false, 1.f,  0.f, 0.7f, 0.40f, 1, 16, 0.00f, true,
          "0 . 2 . 5 . 2 . 8 . 10 . 12 . 14 15" },
        { "Warm Glue",           "Clean",   14.f, 44100.f, 16000.f, 0.20f, -80.f, 0.20f, false, 0.6f,  0.f, 1.0f, 2.0f, 1, 16, 0.10f, true,
          "0 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15" },
    };
    return p;
}
}
