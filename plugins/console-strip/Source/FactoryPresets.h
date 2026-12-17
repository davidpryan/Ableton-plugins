#pragma once
// Factory presets: each lists only the values that differ from the parameter defaults.
// Values are in real units; choices are indices, switches are 0/1.
#include <utility>
#include <vector>

namespace cs
{
struct FactoryPreset
{
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> p = {
        { "Init", "Utility", {} },
        { "Clean Channel", "Utility", { { "hpf", 30.f } } },
        { "Console Glue", "Utility", { { "driveon", 1 }, { "drive", 0.2f }, { "compon", 1 }, { "compthr", -14 }, { "compratio", 2 },
                                       { "compatk", 30 }, { "compauto", 1 }, { "compmakeup", 1.5f } } },
        { "Gate Only", "Utility", { { "eqon", 0 }, { "gateon", 1 }, { "gatethr", -45 } } },

        // Vocals
        { "Lead Vocal", "Vocals", { { "hpf", 90 }, { "lmfgain", -2.5f }, { "lmffreq", 350 }, { "lmfq", 1.2f }, { "hmfgain", 2 }, { "hmffreq", 3200 },
                                    { "hfgain", 3 }, { "hffreq", 10000 }, { "compon", 1 }, { "comptype", 2 }, { "compthr", -22 }, { "compratio", 3 },
                                    { "comprel", 300 }, { "compmakeup", 4 }, { "pulon", 1 }, { "pulhighfreq", 4 }, { "pulhighboost", 3 }, { "pulhighbw", 7 } } },
        { "Airy Pop Vocal", "Vocals", { { "hpf", 110 }, { "lmfgain", -3 }, { "lmffreq", 280 }, { "pulon", 1 }, { "pulhighfreq", 6 }, { "pulhighboost", 5 },
                                        { "pulhighbw", 8 }, { "compon", 1 }, { "comptype", 1 }, { "compthr", -24 }, { "compratio", 4 }, { "compatk", 0.8f },
                                        { "comprel", 120 }, { "compmakeup", 5 }, { "order", 1 } } },
        { "Rap Vocal Upfront", "Vocals", { { "hpf", 100 }, { "lmfgain", -4 }, { "lmffreq", 400 }, { "lmfq", 1.4f }, { "hmfgain", 3.5f }, { "hmffreq", 2800 },
                                           { "eqtype", 1 }, { "compon", 1 }, { "comptype", 1 }, { "compthr", -26 }, { "compratio", 6 }, { "compatk", 0.5f },
                                           { "comprel", 80 }, { "compmakeup", 7 }, { "driveon", 1 }, { "drive", 0.25f } } },
        { "Warm Ballad Vocal", "Vocals", { { "hpf", 80 }, { "lfgain", 1.5f }, { "lffreq", 180 }, { "lfbell", 1 }, { "hfgain", 1.5f }, { "hffreq", 9000 },
                                           { "compon", 1 }, { "comptype", 2 }, { "compthr", -20 }, { "compratio", 2.5f }, { "comprel", 600 },
                                           { "compmakeup", 3 }, { "driveon", 1 }, { "drivetype", 1 }, { "drive", 0.3f } } },
        { "Backing Vocals Tuck", "Vocals", { { "hpf", 160 }, { "lmfgain", -4 }, { "lmffreq", 500 }, { "hmfgain", -2 }, { "hmffreq", 3500 },
                                             { "hfgain", 2 }, { "hffreq", 12000 }, { "compon", 1 }, { "compthr", -24 }, { "compratio", 4 }, { "compmakeup", 3 } } },
        { "Podcast Voice", "Vocals", { { "hpf", 80 }, { "gateon", 1 }, { "gatemode", 1 }, { "gatethr", -48 }, { "gaterange", -20 }, { "lmfgain", -2 },
                                       { "lmffreq", 300 }, { "hmfgain", 2 }, { "hmffreq", 4000 }, { "compon", 1 }, { "comptype", 2 }, { "compthr", -24 },
                                       { "compratio", 4 }, { "compmakeup", 6 } } },

        // Drums
        { "Punchy Kick", "Drums", { { "lfgain", 4 }, { "lffreq", 60 }, { "lfbell", 1 }, { "lmfgain", -5 }, { "lmffreq", 350 }, { "lmfq", 1.5f },
                                    { "hmfgain", 4 }, { "hmffreq", 3500 }, { "eqtype", 1 }, { "gateon", 1 }, { "gatethr", -30 }, { "gaterel", 120 },
                                    { "compon", 1 }, { "comptype", 1 }, { "compthr", -18 }, { "compratio", 4 }, { "compatk", 8 }, { "comprel", 80 }, { "compmakeup", 3 } } },
        { "Passive Kick", "Drums", { { "pulon", 1 }, { "pullowfreq", 2 }, { "pullowboost", 6 }, { "pullowatten", 4 }, { "pulhighfreq", 1 }, { "pulhighboost", 3 },
                                    { "pulhighbw", 4 }, { "compon", 1 }, { "compthr", -16 }, { "compratio", 3 }, { "compatk", 20 }, { "comprel", 100 }, { "compmakeup", 2 } } },
        { "Fat Snare", "Drums", { { "hpf", 80 }, { "lfgain", 3 }, { "lffreq", 200 }, { "lfbell", 1 }, { "lmfgain", -3 }, { "lmffreq", 800 },
                                  { "hmfgain", 3 }, { "hmffreq", 5000 }, { "gateon", 1 }, { "gatethr", -28 }, { "gatehold", 60 }, { "gaterel", 180 },
                                  { "compon", 1 }, { "comptype", 1 }, { "compthr", -20 }, { "compratio", 5 }, { "compatk", 3 }, { "comprel", 90 }, { "compmakeup", 4 },
                                  { "driveon", 1 }, { "drive", 0.35f } } },
        { "Tom Gate", "Drums", { { "hpf", 60 }, { "lmfgain", -4 }, { "lmffreq", 450 }, { "hmfgain", 3 }, { "hmffreq", 4000 }, { "gateon", 1 },
                                 { "gatethr", -32 }, { "gatehold", 120 }, { "gaterel", 400 }, { "gatekey", 120 } } },
        { "Overheads Air", "Drums", { { "hpf", 140 }, { "lmfgain", -2 }, { "lmffreq", 400 }, { "pulon", 1 }, { "pulhighfreq", 5 }, { "pulhighboost", 4 },
                                      { "pulhighbw", 8 }, { "compon", 1 }, { "compthr", -18 }, { "compratio", 2 }, { "compatk", 30 }, { "compauto", 1 } } },
        { "Room Smash", "Drums", { { "compon", 1 }, { "comptype", 1 }, { "compthr", -40 }, { "compratio", 20 }, { "compatk", 0.05f }, { "comprel", 60 },
                                   { "compmakeup", 16 }, { "compmix", 0.5f }, { "driveon", 1 }, { "drive", 0.5f }, { "hpf", 100 } } },
        { "Drum Bus Glue", "Drums", { { "compon", 1 }, { "compthr", -16 }, { "compratio", 4 }, { "compatk", 30 }, { "comprel", 100 }, { "compauto", 1 },
                                      { "compmakeup", 3 }, { "compschp", 90 }, { "pulon", 1 }, { "pullowboost", 3 }, { "pulhighboost", 2 } } },
        { "Hats Tamed", "Drums", { { "hpf", 300 }, { "hmfgain", -3 }, { "hmffreq", 4500 }, { "hmfq", 1.5f }, { "hfgain", 1.5f }, { "hffreq", 12000 },
                                   { "compon", 1 }, { "compthr", -20 }, { "compratio", 2.5f }, { "compatk", 2 } } },

        // Bass
        { "DI Bass", "Bass", { { "hpf", 35 }, { "lfgain", 2 }, { "lffreq", 80 }, { "lmfgain", -3 }, { "lmffreq", 250 }, { "hmfgain", 2.5f }, { "hmffreq", 1200 },
                               { "compon", 1 }, { "comptype", 2 }, { "compthr", -22 }, { "compratio", 4 }, { "compmakeup", 4 }, { "driveon", 1 }, { "drivetype", 1 }, { "drive", 0.3f } } },
        { "Passive Low End", "Bass", { { "pulon", 1 }, { "pullowfreq", 1 }, { "pullowboost", 5 }, { "pullowatten", 3 }, { "hpf", 25 } } },
        { "Grit Bass", "Bass", { { "hpf", 40 }, { "lmfgain", 3 }, { "lmffreq", 900 }, { "driveon", 1 }, { "drive", 0.7f }, { "drivetype", 0 },
                                 { "compon", 1 }, { "comptype", 1 }, { "compthr", -20 }, { "compratio", 6 }, { "compmakeup", 3 } } },
        { "Synth Bass Tight", "Bass", { { "hpf", 30 }, { "lfgain", -2 }, { "lffreq", 120 }, { "lfbell", 1 }, { "compon", 1 }, { "compthr", -18 },
                                        { "compratio", 4 }, { "compatk", 15 }, { "comprel", 80 }, { "compmakeup", 2 } } },

        // Guitars and keys
        { "Acoustic Guitar", "Guitar and Keys", { { "hpf", 90 }, { "lmfgain", -3 }, { "lmffreq", 250 }, { "hmfgain", 1.5f }, { "hmffreq", 3000 },
                                                  { "pulon", 1 }, { "pulhighfreq", 4 }, { "pulhighboost", 3 }, { "compon", 1 }, { "comptype", 2 },
                                                  { "compthr", -20 }, { "compratio", 3 }, { "compmakeup", 2 } } },
        { "Electric Guitar Mid Push", "Guitar and Keys", { { "hpf", 100 }, { "lpf", 9000 }, { "lmfgain", -2 }, { "lmffreq", 300 }, { "hmfgain", 3 },
                                                           { "hmffreq", 1800 }, { "eqtype", 1 } } },
        { "Piano Polish", "Guitar and Keys", { { "hpf", 40 }, { "lmfgain", -2 }, { "lmffreq", 400 }, { "hfgain", 2 }, { "hffreq", 8000 },
                                               { "compon", 1 }, { "compthr", -18 }, { "compratio", 2 }, { "compatk", 20 }, { "compauto", 1 } } },
        { "Rhodes Warmth", "Guitar and Keys", { { "hpf", 50 }, { "lfgain", 2 }, { "lffreq", 150 }, { "hfgain", -2 }, { "hffreq", 6000 },
                                                { "driveon", 1 }, { "drivetype", 1 }, { "drive", 0.45f } } },
        { "Pad Tame", "Guitar and Keys", { { "hpf", 150 }, { "lmfgain", -3 }, { "lmffreq", 500 }, { "lmfq", 0.6f }, { "pulon", 1 },
                                           { "pulattensel", 1 }, { "pulhighatten", 3 } } },

        // Bus and master
        { "Mix Bus Glue", "Bus", { { "compon", 1 }, { "compthr", -12 }, { "compratio", 2 }, { "compatk", 30 }, { "compauto", 1 }, { "compmakeup", 1.5f },
                                   { "compschp", 120 }, { "driveon", 1 }, { "drive", 0.15f } } },
        { "Passive Master Sheen", "Bus", { { "pulon", 1 }, { "pullowfreq", 1 }, { "pullowboost", 2 }, { "pullowatten", 1 }, { "pulhighfreq", 6 },
                                          { "pulhighboost", 2 }, { "pulhighbw", 9 }, { "pulattensel", 2 }, { "pulhighatten", 1 } } },
        { "Tape Bus", "Bus", { { "driveon", 1 }, { "drivetype", 2 }, { "drive", 0.4f }, { "compon", 1 }, { "comptype", 2 }, { "compthr", -10 },
                               { "compratio", 2 }, { "comprel", 500 } } },
        { "Lo-Fi Bus", "Bus", { { "hpf", 180 }, { "lpf", 5000 }, { "driveon", 1 }, { "drivetype", 2 }, { "drive", 0.7f }, { "compon", 1 },
                                { "compthr", -24 }, { "compratio", 6 }, { "compmakeup", 6 } } },
        { "Parallel Crush", "Bus", { { "compon", 1 }, { "comptype", 1 }, { "compthr", -36 }, { "compratio", 12 }, { "compatk", 0.2f }, { "comprel", 70 },
                                     { "compmakeup", 12 }, { "compmix", 0.35f } } },

        // Character
        { "Tube Channel", "Character", { { "driveon", 1 }, { "drivetype", 1 }, { "drive", 0.55f }, { "pulon", 1 }, { "pullowboost", 2 }, { "pulhighboost", 2 } } },
        { "Console Overdrive", "Character", { { "input", 6 }, { "driveon", 1 }, { "drivepos", 0 }, { "drive", 0.75f }, { "output", -6 } } },
        { "Telephone Strip", "Character", { { "hpf", 350 }, { "lpf", 3200 }, { "hmfgain", 8 }, { "hmffreq", 1500 }, { "hmfq", 1.5f },
                                            { "driveon", 1 }, { "drive", 0.6f }, { "compon", 1 }, { "compthr", -24 }, { "compratio", 8 }, { "compmakeup", 6 } } },
    };
    return p;
}
} // namespace cs
