#pragma once
#include <utility>
#include <vector>

namespace acousticbody
{
// A preset is a list of (parameter id, value) overrides. Everything not listed resets to the
// parameter default first, so presets never inherit leftovers from the previous one.
// Choice parameters take their index:
//   body 0 Dreadnought, 1 Jumbo, 2 Orchestra (OM), 3 Parlor, 4 Classical, 5 Archtop, 6 Resonator
//   mic1Type/mic2Type 0 Small condenser, 1 Large condenser, 2 Ribbon, 3 Dynamic, 4 Omni
//   setup 0 Single mic, 1 Two-mic blend, 2 Stereo pair
// Positions: 0 = 12th fret, 0.5 = sound hole, 0.75 = bridge, 1 = lower bout. Distances in cm.
struct FactoryPreset
{
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> values;
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
        { "Init", "Utility", {} },
        { "Mic + DI", "Utility", { { "di", 0.35f } } },
        { "Fix Harsh Piezo", "Utility", { { "piezo", 1.f }, { "bodyAmt", 1.1f }, { "mic1Pos", 0.3f }, { "mic1Dist", 25.f }, { "room", 0.1f } } },

        { "12th Fret Condenser", "Mic Positions", { { "mic1Pos", 0.04f }, { "mic1Dist", 20.f }, { "mic1Type", 0.f } } },
        { "Sound Hole Boom", "Mic Positions", { { "mic1Pos", 0.5f }, { "mic1Dist", 7.f }, { "mic1Type", 1.f }, { "lowCut", 50.f } } },
        { "Neck Joint Sweet Spot", "Mic Positions", { { "mic1Pos", 0.3f }, { "mic1Dist", 18.f }, { "mic1Type", 0.f } } },
        { "Bridge Warmth", "Mic Positions", { { "mic1Pos", 0.76f }, { "mic1Dist", 15.f }, { "mic1Type", 0.f } } },
        { "Lower Bout Thump", "Mic Positions", { { "mic1Pos", 0.95f }, { "mic1Dist", 12.f }, { "mic1Type", 1.f } } },
        { "Singer-Songwriter LDC", "Mic Positions", { { "mic1Pos", 0.32f }, { "mic1Dist", 35.f }, { "mic1Type", 1.f }, { "room", 0.2f } } },
        { "Ribbon Across the Room", "Mic Positions", { { "mic1Pos", 0.5f }, { "mic1Dist", 90.f }, { "mic1Type", 2.f }, { "room", 0.45f }, { "roomSize", 0.55f } } },

        { "Classic Spaced Pair", "Stereo", { { "setup", 2.f }, { "mic1Pos", 0.05f }, { "mic1Dist", 25.f }, { "mic2Pos", 0.8f }, { "mic2Dist", 30.f }, { "width", 1.f } } },
        { "Close XY", "Stereo", { { "setup", 2.f }, { "mic1Pos", 0.42f }, { "mic1Dist", 18.f }, { "mic2Pos", 0.58f }, { "mic2Dist", 18.f }, { "width", 0.8f } } },
        { "Fret and Body Blend", "Stereo", { { "setup", 1.f }, { "mic1Pos", 0.05f }, { "mic1Dist", 15.f }, { "mic2Pos", 0.65f }, { "mic2Dist", 22.f }, { "mic2Type", 1.f }, { "blend", 0.4f } } },
        { "Indie Wide", "Stereo", { { "setup", 2.f }, { "mic1Pos", 0.1f }, { "mic1Dist", 40.f }, { "mic2Pos", 0.9f }, { "mic2Dist", 60.f }, { "mic2Type", 2.f }, { "width", 1.4f }, { "room", 0.3f } } },
        { "Pop Strummer", "Stereo", { { "setup", 2.f }, { "mic1Pos", 0.08f }, { "mic1Dist", 22.f }, { "mic2Pos", 0.72f }, { "mic2Dist", 26.f }, { "air", 0.5f }, { "lowCut", 100.f }, { "piezo", 0.7f } } },

        { "Big Dreadnought Strum", "Bodies", { { "body", 0.f }, { "size", 0.3f }, { "mic1Pos", 0.25f }, { "mic1Dist", 25.f } } },
        { "Jumbo Shimmer", "Bodies", { { "body", 1.f }, { "air", 0.4f }, { "ring", 0.3f }, { "mic1Pos", 0.15f }, { "mic1Dist", 22.f } } },
        { "OM Fingerstyle", "Bodies", { { "body", 2.f }, { "mic1Pos", 0.35f }, { "mic1Dist", 20.f }, { "ring", 0.2f }, { "room", 0.2f } } },
        { "Parlor Blues", "Bodies", { { "body", 3.f }, { "mic1Pos", 0.4f }, { "mic1Dist", 15.f }, { "mic1Type", 2.f }, { "room", 0.2f }, { "roomSize", 0.25f } } },
        { "Nylon Bossa", "Bodies", { { "body", 4.f }, { "mic1Pos", 0.4f }, { "mic1Dist", 25.f }, { "mic1Type", 1.f }, { "ring", -0.2f }, { "piezo", 0.8f } } },
        { "Jazz Archtop", "Bodies", { { "body", 5.f }, { "mic1Pos", 0.6f }, { "mic1Dist", 20.f }, { "mic1Type", 2.f }, { "air", 0.f }, { "lowCut", 70.f } } },
        { "Resonator Slide", "Bodies", { { "body", 6.f }, { "mic1Pos", 0.6f }, { "mic1Dist", 12.f }, { "mic1Type", 3.f }, { "room", 0.15f } } },

        { "Folk Room", "Spaces", { { "body", 2.f }, { "mic1Pos", 0.35f }, { "mic1Dist", 50.f }, { "room", 0.45f }, { "roomSize", 0.5f } } },
        { "Campfire Close", "Spaces", { { "mic1Pos", 0.48f }, { "mic1Dist", 6.f }, { "mic1Type", 4.f }, { "room", 0.f }, { "ring", 0.2f } } },
        { "Lo-fi Bedroom", "Spaces", { { "body", 3.f }, { "mic1Type", 3.f }, { "mic1Pos", 0.4f }, { "mic1Dist", 30.f }, { "lowCut", 150.f }, { "room", 0.3f }, { "roomSize", 0.15f } } },
        { "Hall Ballad", "Spaces", { { "setup", 2.f }, { "mic1Pos", 0.2f }, { "mic1Dist", 70.f }, { "mic2Pos", 0.8f }, { "mic2Dist", 80.f }, { "room", 0.75f }, { "roomSize", 1.f }, { "air", 0.3f } } },
        { "Tight Mix Guitar", "Spaces", { { "lowCut", 140.f }, { "bodyAmt", 0.7f }, { "air", 0.3f }, { "mic1Pos", 0.15f }, { "mic1Dist", 25.f }, { "room", 0.05f } } },
        { "Big Body, Small Room", "Spaces", { { "body", 1.f }, { "size", 0.6f }, { "bodyAmt", 1.3f }, { "mic1Pos", 0.55f }, { "mic1Dist", 30.f }, { "room", 0.35f }, { "roomSize", 0.2f } } },
    };
    return presets;
}
} // namespace acousticbody
