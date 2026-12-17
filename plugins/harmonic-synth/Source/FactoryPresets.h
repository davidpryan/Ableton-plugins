#pragma once
// Factory presets: each lists only the values that differ from the parameter defaults, the two drawn
// spectra (a built-in shape name, or 64 levels) and optionally a procedural resynthesis table
// ("table:<name>", see makeTable). Values are in real units; choices are indices, switches are 0/1.
#include <utility>
#include <vector>

namespace hs
{
struct FactoryPreset
{
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> values;
    const char* specA;
    const char* specB;
    const char* table;   // nullptr = keep no table
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> p = {
        { "Init", "Utility", {}, "Saw", "Square", nullptr },
        { "Init Sine", "Utility", {}, "Sine", "Saw", nullptr },
        { "Init Resynth", "Utility", { { "source", 1 } }, "Saw", "Square", "table:Pluck" },

        // Keys
        { "Additive Organ", "Keys", { { "ampattack", 2 }, { "amprelease", 60 }, { "width", 0.5f }, { "lfopitch", 0.06f }, { "lforate", 6.5f },
                                      { "velamp", 0 } }, "Organ", "Organ", nullptr },
        { "Glass Piano", "Keys", { { "damping", 0.45f }, { "stretch", 0.03f }, { "ampsustain", 0 }, { "ampdecay", 3500 }, { "amprelease", 400 },
                                   { "fenv", 0.35f }, { "cutoff", 2500 }, { "envdecay", 900 }, { "fvel", 0.5f }, { "velamp", 0.7f } },
          "Bright", "Bright", nullptr },
        { "Kalimba", "Keys", { { "damping", 0.7f }, { "stretch", 0.18f }, { "ampsustain", 0 }, { "ampdecay", 1800 }, { "amprelease", 300 },
                               { "partials", 12 }, { "velamp", 0.8f } }, "Bell", "Sine", nullptr },
        { "Tine Keys", "Keys", { { "damping", 0.55f }, { "morph", 0 }, { "envmorph", 0.7f }, { "envdecay", 250 }, { "ampsustain", 0.15f },
                                 { "ampdecay", 2500 }, { "amprelease", 350 }, { "velamp", 0.7f }, { "fvel", 0.3f }, { "width", 0.5f } },
          "Soft", "Bright", nullptr },

        // Pads
        { "Morph Pad", "Pads", { { "ampattack", 900 }, { "amprelease", 1800 }, { "envattack", 3500 }, { "envsustain", 1 }, { "envmorph", 1 },
                                 { "detune", 0.35f }, { "width", 0.8f }, { "cutoff", 6000 } }, "Saw", "Vowel O", nullptr },
        { "Choir Drift", "Pads", { { "ampattack", 700 }, { "amprelease", 1500 }, { "lfomorph", 0.45f }, { "morph", 0.5f }, { "lforate", 0.12f },
                                   { "detune", 0.5f }, { "width", 0.9f }, { "lfopitch", 0.03f } }, "Vowel A", "Vowel U", nullptr },
        { "String Machine", "Pads", { { "ampattack", 400 }, { "amprelease", 900 }, { "detune", 0.8f }, { "width", 1 }, { "cutoff", 5000 },
                                      { "reso", 0.1f }, { "tilt", -1.5f } }, "Strings", "Strings", nullptr },
        { "Shimmer Field", "Pads", { { "ampattack", 1500 }, { "amprelease", 3000 }, { "detune", 0.6f }, { "width", 1 }, { "tilt", 3 },
                                     { "stretch", 0.02f }, { "lfomorph", 0.3f }, { "morph", 0.4f }, { "lforate", 0.08f } }, "Octaves", "Fifths", nullptr },
        { "Breathing Pad", "Pads", { { "source", 1 }, { "scan", 0.5f }, { "scanloop", 1 }, { "ampattack", 600 }, { "amprelease", 1500 },
                                     { "width", 0.8f }, { "detune", 0.3f } }, "Saw", "Square", "table:Breath" },

        // Bells
        { "Tubular Bell", "Bells", { { "stretch", 0.22f }, { "damping", 0.35f }, { "ampsustain", 0 }, { "ampdecay", 6000 }, { "amprelease", 2500 },
                                     { "velamp", 0.6f }, { "width", 0.6f } }, "Bell", "Bell", nullptr },
        { "Glass Bell", "Bells", { { "stretch", 0.4f }, { "damping", 0.5f }, { "partials", 16 }, { "ampsustain", 0 }, { "ampdecay", 4000 },
                                   { "amprelease", 2000 }, { "phase", 1 }, { "width", 0.7f } }, "Triangle", "Triangle", nullptr },
        { "Bell Strike", "Bells", { { "source", 1 }, { "stretch", 0.2f }, { "ampsustain", 1 }, { "amprelease", 2500 }, { "width", 0.6f } },
          "Bell", "Bell", "table:Bell Strike" },

        // Bass
        { "Additive Sub", "Bass", { { "voicemode", 2 }, { "glide", 40 }, { "partials", 6 }, { "tilt", -6 }, { "ampsustain", 1 }, { "amprelease", 80 },
                                    { "width", 0 }, { "tune", -12 } }, "Saw", "Saw", nullptr },
        { "Drawn Bass", "Bass", { { "voicemode", 1 }, { "cutoff", 300 }, { "reso", 0.55f }, { "fenv", 0.55f }, { "envdecay", 280 },
                                  { "keytrack", 0.7f }, { "width", 0.1f }, { "tune", -12 }, { "amprelease", 60 } }, "Square", "Saw", nullptr },
        { "Formant Bass", "Bass", { { "voicemode", 1 }, { "envmorph", 1 }, { "envdecay", 350 }, { "tune", -12 }, { "width", 0.1f },
                                    { "amprelease", 70 } }, "Vowel U", "Vowel A", nullptr },

        // Leads
        { "Hollow Lead", "Leads", { { "voicemode", 2 }, { "glide", 90 }, { "lfopitch", 0.08f }, { "lforate", 5.5f }, { "cutoff", 4500 },
                                    { "reso", 0.3f }, { "amprelease", 200 } }, "Hollow", "Hollow", nullptr },
        { "Talking Lead", "Leads", { { "voicemode", 2 }, { "glide", 60 }, { "source", 1 }, { "scan", 0 }, { "lfomorph", 0.5f }, { "morph", 0.5f },
                                     { "lfosync", 5 }, { "amprelease", 150 } }, "Saw", "Square", "table:Vowels" },
        { "Brass Section", "Leads", { { "envmorph", 0.8f }, { "envattack", 60 }, { "envdecay", 500 }, { "envsustain", 0.5f }, { "ampattack", 25 },
                                      { "detune", 0.4f }, { "width", 0.6f }, { "fvel", 0.4f } }, "Soft", "Brass", nullptr },

        // Motion
        { "Spectral Sweep", "Motion", { { "source", 1 }, { "scan", 0.6f }, { "scanloop", 1 }, { "width", 0.7f }, { "amprelease", 600 } },
          "Saw", "Square", "table:Sweep" },
        { "Comb Phaser", "Motion", { { "ftype", 4 }, { "cutoff", 600 }, { "reso", 0.4f }, { "lfocut", 0.6f }, { "lforate", 0.15f },
                                     { "keytrack", 1 }, { "ampattack", 300 }, { "amprelease", 1200 }, { "width", 0.8f } }, "Saw", "Saw", nullptr },
        { "Vowel Sequence", "Motion", { { "source", 1 }, { "scan", 1 }, { "scanloop", 1 }, { "amprelease", 400 }, { "width", 0.5f } },
          "Saw", "Square", "table:Vowels" },
        { "Resonant Partials", "Motion", { { "ftype", 2 }, { "cutoff", 900 }, { "reso", 0.8f }, { "lfocut", 0.7f }, { "lfosync", 3 },
                                           { "keytrack", 0.8f }, { "amprelease", 500 } }, "Saw", "Saw", nullptr },

        // Resynth
        { "Pluck Resynth", "Resynth", { { "source", 1 }, { "amprelease", 400 }, { "width", 0.5f } }, "Saw", "Square", "table:Pluck" },
        { "Slow Swell", "Resynth", { { "source", 1 }, { "scan", 0.3f }, { "ampattack", 300 }, { "amprelease", 1200 }, { "detune", 0.25f },
                                     { "width", 0.7f } }, "Saw", "Square", "table:Swell" },
    };
    return p;
}
} // namespace hs
