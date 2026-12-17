#pragma once
// Factory presets: each lists only the values that differ from the parameter defaults, plus a
// step pattern (see parsePattern: note offset, then a = accent, s = slide, r = rest).
// Values are in real units; choices are indices, switches are 0/1.
#include <utility>
#include <vector>

namespace ml
{
struct FactoryPreset
{
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> values;
    const char* pattern;   // nullptr = the default pattern
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> p = {
        { "Init", "Utility", {}, nullptr },
        { "Init Sequencer", "Utility", { { "seqmode", 1 } }, nullptr },

        // Acid: diode ladder, sequencer on
        { "Classic Acid", "Acid", { { "seqmode", 1 }, { "cutoff", 380 }, { "reso", 0.78f }, { "envmod", 0.62f }, { "decay", 320 },
                                    { "accent", 0.75f }, { "fdrive", 0.35f } },
          "0a 0 12s 0 r 0 10 0a 3s 3 0 12a r 7 0s 12" },
        { "Squelch Box", "Acid", { { "seqmode", 1 }, { "cutoff", 260 }, { "reso", 0.9f }, { "envmod", 0.8f }, { "decay", 220 },
                                   { "accent", 0.9f }, { "drive", 0.35f }, { "drivetype", 1 }, { "volume", -9 } },
          "0 0a 0 12s 12 r 0 3a 0 0 15s 12 0a r 10 7s" },
        { "Rubber Line", "Acid", { { "seqmode", 1 }, { "wave", 1 }, { "cutoff", 300 }, { "reso", 0.7f }, { "envmod", 0.55f }, { "decay", 450 },
                                   { "accent", 0.6f }, { "glide", 90 } },
          "0 r 0s 12 r 0 0a r 7s 10 r 0 3a 0 r 12s" },
        { "Acid Rave", "Acid", { { "seqmode", 1 }, { "cutoff", 420 }, { "reso", 0.85f }, { "envmod", 0.7f }, { "decay", 280 },
                                 { "accent", 0.85f }, { "drive", 0.55f }, { "drivetype", 2 }, { "dlyon", 1 }, { "dlytime", 2 },
                                 { "dlyfb", 0.45f }, { "dlymix", 0.22f }, { "volume", -10 } },
          "0a 12s 0 0 12a 0 10s 12 0a 0 7 0 12s 15a 12 0" },
        { "Hypnotic 303", "Acid", { { "seqmode", 1 }, { "cutoff", 220 }, { "reso", 0.82f }, { "envmod", 0.4f }, { "decay", 900 },
                                    { "accent", 0.5f }, { "lfocut", 0.25f }, { "lfosync", 1 }, { "lfoshape", 1 }, { "dlyon", 1 }, { "dlytime", 4 } },
          "0 0 0s 0 0 0a 0 0s 0 0 0 0a 0s 0 0 0" },
        { "Slide Machine", "Acid", { { "seqmode", 1 }, { "cutoff", 500 }, { "reso", 0.7f }, { "envmod", 0.5f }, { "decay", 600 },
                                     { "glide", 120 }, { "accent", 0.6f } },
          "0s 12s 7s 3s 0 r 12s 15s 10s 7 r 0a 3s 5s 7s 12a" },
        { "Acid Trance 140", "Acid", { { "seqmode", 1 }, { "seqrate", 1 }, { "cutoff", 650 }, { "reso", 0.65f }, { "envmod", 0.45f },
                                       { "decay", 250 }, { "accent", 0.7f }, { "dlyon", 1 }, { "dlytime", 2 }, { "dlyfb", 0.5f },
                                       { "dlymix", 0.3f }, { "dlytone", 2500 } },
          "0 12 0 12a 0 10 0 12 0 12s 15 12 0a 10 7 12" },
        { "Swung Acid", "Acid", { { "seqmode", 1 }, { "swing", 0.22f }, { "cutoff", 340 }, { "reso", 0.75f }, { "envmod", 0.6f },
                                  { "decay", 380 }, { "accent", 0.7f } },
          "0a 0 r 0 12s 0 r 3a 0 r 10s 0 0a r 7 0" },

        // Bass: transistor ladder, played from MIDI
        { "Fat Ladder Bass", "Bass", { { "model", 0 }, { "wave", 0.5f }, { "sub", 0.6f }, { "cutoff", 420 }, { "reso", 0.3f }, { "envmod", 0.35f },
                                       { "decay", 500 }, { "fsustain", 0.2f }, { "keytrack", 0.5f }, { "asustain", 1 }, { "arelease", 60 } }, nullptr },
        { "Deep Sub", "Bass", { { "model", 0 }, { "wave", 1 }, { "sub", 1 }, { "cutoff", 160 }, { "reso", 0.1f }, { "envmod", 0.15f },
                                { "decay", 300 }, { "asustain", 1 }, { "arelease", 80 }, { "accent", 0.2f } }, nullptr },
        { "Funk Square", "Bass", { { "model", 1 }, { "wave", 1 }, { "pw", 0.35f }, { "cutoff", 700 }, { "reso", 0.45f }, { "envmod", 0.55f },
                                   { "decay", 180 }, { "adecay", 300 }, { "asustain", 0.4f }, { "arelease", 40 }, { "glide", 0 } }, nullptr },
        { "Detroit Pluck", "Bass", { { "model", 0 }, { "cutoff", 300 }, { "reso", 0.55f }, { "envmod", 0.7f }, { "decay", 140 },
                                     { "adecay", 220 }, { "asustain", 0 }, { "arelease", 120 }, { "dlyon", 1 }, { "dlytime", 2 } }, nullptr },
        { "Driven Ladder", "Bass", { { "model", 0 }, { "wave", 0.3f }, { "sub", 0.4f }, { "cutoff", 600 }, { "reso", 0.5f }, { "envmod", 0.4f },
                                     { "fdrive", 0.85f }, { "drive", 0.45f }, { "volume", -9 }, { "asustain", 1 } }, nullptr },

        // Lead
        { "Mono Lead", "Lead", { { "model", 0 }, { "wave", 0.6f }, { "cutoff", 1800 }, { "reso", 0.35f }, { "envmod", 0.3f }, { "decay", 800 },
                                 { "fsustain", 0.4f }, { "glide", 140 }, { "glidemode", 1 }, { "lfopitch", 0.12f }, { "lforate", 5.5f },
                                 { "asustain", 1 }, { "arelease", 200 }, { "dlyon", 1 }, { "dlytime", 4 }, { "dlymix", 0.2f } }, nullptr },
        { "Screaming Ladder", "Lead", { { "model", 0 }, { "cutoff", 1200 }, { "reso", 0.88f }, { "envmod", 0.5f }, { "decay", 600 },
                                        { "fsustain", 0.3f }, { "drive", 0.6f }, { "drivetype", 1 }, { "glide", 80 }, { "asustain", 1 },
                                        { "arelease", 150 }, { "volume", -12 } }, nullptr },
        { "Self-Osc Whistle", "Lead", { { "model", 0 }, { "noise", 0.05f }, { "cutoff", 260 }, { "reso", 1 }, { "envmod", 0 }, { "keytrack", 1 },
                                        { "sub", 0 }, { "wave", 0 }, { "fdrive", 0 }, { "glide", 100 }, { "glidemode", 1 }, { "asustain", 1 },
                                        { "arelease", 200 }, { "volume", -14 }, { "lfopitch", 0.1f }, { "lforate", 5 } }, nullptr },
        { "Square Hook", "Lead", { { "model", 1 }, { "wave", 1 }, { "pw", 0.25f }, { "lfopw", 0.4f }, { "lforate", 0.6f }, { "cutoff", 2400 },
                                   { "reso", 0.25f }, { "envmod", 0.25f }, { "asustain", 0.9f }, { "arelease", 120 } }, nullptr },

        // Motion
        { "Wobble", "Motion", { { "model", 0 }, { "wave", 0.4f }, { "sub", 0.7f }, { "cutoff", 220 }, { "reso", 0.6f }, { "envmod", 0 },
                                { "lfocut", 0.75f }, { "lfosync", 4 }, { "asustain", 1 }, { "drive", 0.3f } }, nullptr },
        { "Random Filter", "Motion", { { "seqmode", 1 }, { "cutoff", 500 }, { "reso", 0.7f }, { "envmod", 0.3f }, { "lfoshape", 4 },
                                       { "lfosync", 5 }, { "lfocut", 0.5f } },
          "0 0 0 0 0a 0 0 0 0 0 0 0 0a 0 0 0" },
        { "Resonant Sweep", "Motion", { { "cutoff", 150 }, { "reso", 0.85f }, { "envmod", 0.2f }, { "lfocut", 0.9f }, { "lfoshape", 1 },
                                        { "lforate", 0.15f }, { "asustain", 1 } }, nullptr },
    };
    return p;
}
} // namespace ml
