#pragma once
#include <vector>

namespace fs
{
// Ranges: formant -12..12 st, depth 0..1, size 0..1, decay 0.2..20 s, damping 0..1,
// predelay 0..250 ms, lowcut 20..1000 Hz, mix 0..1, width 0..1, output -24..12 dB.
// 'link': the Depth macro scales both formant and mix.
struct FactoryPreset
{
    const char* name;
    const char* category;
    float formant, depth, size, decay, damping, predelay, lowcut, mix, width, output;
    bool link;
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
        // name, category, formant, depth, size, decay, damping, predelay, lowcut, mix, width, output, link
        { "Init",                 "Utility",    0.0f, 1.0f, 0.50f,  2.5f, 0.40f,  20.0f, 150.0f, 0.30f, 1.0f,  0.0f, true  },

        // Oxis Vocal
        { "Oxis Signature",       "Oxis Vocal", 3.0f, 1.0f, 0.70f,  4.5f, 0.45f,  30.0f, 180.0f, 0.38f, 1.0f, -1.0f, true  },
        { "Oxis Halo",            "Oxis Vocal", 5.0f, 0.9f, 0.80f,  6.0f, 0.35f,  40.0f, 220.0f, 0.45f, 1.0f, -2.0f, true  },
        { "Oxis Lift",            "Oxis Vocal", 2.0f, 1.0f, 0.60f,  3.2f, 0.50f,  25.0f, 160.0f, 0.30f, 0.9f,  0.0f, true  },
        { "Oxis Dark Bloom",      "Oxis Vocal",-3.0f, 0.9f, 0.75f,  5.5f, 0.65f,  35.0f, 200.0f, 0.40f, 1.0f, -1.5f, true  },
        { "Oxis Glass Choir",     "Oxis Vocal", 7.0f, 0.8f, 0.85f,  8.0f, 0.30f,  50.0f, 250.0f, 0.50f, 1.0f, -3.0f, true  },
        { "Oxis Intimate",        "Oxis Vocal", 1.5f, 0.8f, 0.35f,  1.8f, 0.55f,  12.0f, 140.0f, 0.22f, 0.8f,  0.0f, true  },
        { "Oxis Wide Open",       "Oxis Vocal", 4.0f, 1.0f, 0.90f,  7.0f, 0.40f,  45.0f, 200.0f, 0.42f, 1.0f, -2.0f, true  },

        // Subtle
        { "Gentle Air",           "Subtle",     1.0f, 0.6f, 0.40f,  1.6f, 0.50f,  10.0f, 180.0f, 0.15f, 0.8f,  0.0f, true  },
        { "Small Room Warmth",    "Subtle",     0.0f, 0.5f, 0.20f,  0.8f, 0.60f,   5.0f, 120.0f, 0.15f, 0.7f,  0.0f, true  },
        { "Close Plate",          "Subtle",     0.5f, 0.6f, 0.35f,  1.4f, 0.35f,   8.0f, 160.0f, 0.18f, 0.9f,  0.0f, true  },
        { "Whisper Space",        "Subtle",     0.0f, 0.4f, 0.45f,  2.0f, 0.55f,  15.0f, 200.0f, 0.12f, 1.0f,  0.0f, true  },
        { "Tight Shimmer",        "Subtle",     2.0f, 0.5f, 0.30f,  1.2f, 0.30f,   6.0f, 220.0f, 0.14f, 0.9f,  0.0f, true  },
        { "Lead Polish",          "Subtle",     1.0f, 0.5f, 0.50f,  2.2f, 0.45f,  20.0f, 250.0f, 0.16f, 1.0f, -0.5f, true  },

        // Gender
        { "Feminine Lift",        "Gender",     4.0f, 1.0f, 0.45f,  2.0f, 0.45f,  15.0f, 160.0f, 0.18f, 0.9f,  0.0f, false },
        { "Feminine Bright",      "Gender",     6.0f, 1.0f, 0.50f,  2.4f, 0.35f,  18.0f, 180.0f, 0.20f, 1.0f, -1.0f, false },
        { "Masculine Depth",      "Gender",    -4.0f, 1.0f, 0.45f,  2.0f, 0.55f,  15.0f, 120.0f, 0.18f, 0.9f,  0.0f, false },
        { "Masculine Chest",      "Gender",    -6.0f, 1.0f, 0.40f,  1.8f, 0.60f,  12.0f,  90.0f, 0.15f, 0.8f,  1.0f, false },
        { "Androgynous",          "Gender",     2.0f, 0.7f, 0.50f,  2.5f, 0.45f,  20.0f, 150.0f, 0.22f, 1.0f,  0.0f, true  },
        { "Child Voice",          "Gender",    10.0f, 1.0f, 0.35f,  1.5f, 0.30f,  10.0f, 250.0f, 0.15f, 0.9f, -2.0f, false },
        { "Giant",                "Gender",   -11.0f, 1.0f, 0.65f,  3.5f, 0.70f,  25.0f,  60.0f, 0.25f, 1.0f,  1.0f, false },

        // Ambient
        { "Cathedral",            "Ambient",    0.0f, 0.8f, 0.95f, 10.0f, 0.40f,  60.0f, 200.0f, 0.45f, 1.0f, -3.0f, true  },
        { "Endless Hall",         "Ambient",    2.0f, 0.9f, 1.00f, 16.0f, 0.35f,  80.0f, 250.0f, 0.50f, 1.0f, -4.0f, true  },
        { "Soft Cloud",           "Ambient",    3.0f, 0.8f, 0.80f,  7.5f, 0.55f,  35.0f, 220.0f, 0.42f, 1.0f, -2.0f, true  },
        { "Night Drift",          "Ambient",   -2.0f, 0.8f, 0.85f,  9.0f, 0.70f,  50.0f, 180.0f, 0.40f, 1.0f, -2.0f, true  },
        { "Frozen Lake",          "Ambient",    5.0f, 0.7f, 0.90f, 14.0f, 0.20f,  70.0f, 300.0f, 0.48f, 1.0f, -4.0f, true  },
        { "Warm Pad Bath",        "Ambient",   -1.0f, 0.7f, 0.80f,  8.0f, 0.75f,  30.0f, 160.0f, 0.38f, 1.0f, -2.0f, true  },
        { "Dream Sequence",       "Ambient",    4.0f, 1.0f, 0.90f, 12.0f, 0.45f,  90.0f, 240.0f, 0.55f, 1.0f, -4.0f, true  },

        // Creative
        { "Chipmunk Wash",        "Creative",   9.0f, 1.0f, 0.60f,  4.0f, 0.30f,  20.0f, 300.0f, 0.35f, 1.0f, -2.0f, true  },
        { "Ogre Cave",            "Creative",  -10.0f,1.0f, 0.75f,  6.0f, 0.75f,  40.0f,  80.0f, 0.40f, 1.0f,  0.0f, true  },
        { "Alien Choir",          "Creative",  12.0f, 1.0f, 0.85f,  9.0f, 0.25f,  60.0f, 350.0f, 0.55f, 1.0f, -4.0f, true  },
        { "Robot Hall",           "Creative",  -7.0f, 1.0f, 0.70f,  5.0f, 0.50f, 120.0f, 200.0f, 0.45f, 0.6f, -2.0f, false },
        { "Slapback Formant",     "Creative",   6.0f, 0.9f, 0.15f,  0.6f, 0.40f, 150.0f, 200.0f, 0.35f, 0.5f, -1.0f, true  },
        { "Pre-Delay Echo Room",  "Creative",   3.0f, 0.8f, 0.55f,  3.0f, 0.45f, 220.0f, 220.0f, 0.38f, 1.0f, -2.0f, true  },
        { "Inverse Dimension",    "Creative",  -5.0f, 0.9f, 0.90f, 11.0f, 0.30f,  10.0f, 400.0f, 0.60f, 1.0f, -5.0f, true  },
        { "Mono Cavern",          "Creative",  -2.0f, 0.8f, 0.80f,  7.0f, 0.60f,  30.0f, 150.0f, 0.45f, 0.0f, -2.0f, true  },

        // Utility
        { "Dry Formant Only",     "Utility",    3.0f, 1.0f, 0.50f,  2.5f, 0.40f,   0.0f, 150.0f, 0.00f, 1.0f,  0.0f, false },
        { "Reverb Only",          "Utility",    0.0f, 0.0f, 0.60f,  3.5f, 0.45f,  20.0f, 150.0f, 1.00f, 1.0f, -6.0f, false },
        { "Vocal Send 100%",      "Utility",    2.0f, 1.0f, 0.65f,  4.0f, 0.45f,  25.0f, 200.0f, 1.00f, 1.0f, -6.0f, false },
        { "Mono Safe Vocal",      "Utility",    1.0f, 0.7f, 0.45f,  2.2f, 0.50f,  15.0f, 200.0f, 0.22f, 0.2f,  0.0f, true  },
    };
    return presets;
}
} // namespace fs
