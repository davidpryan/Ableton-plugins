#include "Presets.h"

namespace sm
{
namespace
{
GenSpec g(Category c, uint32_t seed, float pitch = -1, float decay = -1, float tone = -1, float noise = -1, float drive = -1)
{
    GenSpec s; s.category = c; s.seed = seed; s.pitch = pitch; s.decay = decay; s.tone = tone; s.noise = noise; s.drive = drive;
    return s;
}
FactoryKit kit(const char* name, std::array<GenSpec, kNumPads> pads, std::array<std::string, kNumPads> lanes, float swing = 0, int length = 16)
{
    FactoryKit k;
    k.name = name; k.pads = pads; k.lanes = lanes; k.swing = swing; k.length = length;
    for (int i = 0; i < kNumPads; ++i) { k.decay[(size_t) i] = 1.0f; k.levelDb[(size_t) i] = 0.0f; }
    k.levelDb[3] = -4.0f; k.levelDb[4] = -5.0f; k.levelDb[7] = -8.0f;
    k.pan[3] = 0.15f; k.pan[4] = -0.15f; k.pan[5] = -0.3f; k.pan[6] = 0.3f;
    return k;
}
using C = Category;
} // namespace

const std::vector<FactoryKit>& factoryKits()
{
    static const std::vector<FactoryKit> kits = [] {
        std::vector<FactoryKit> v;
        // Pad roles: 1 kick, 2 snare, 3 clap, 4 closed hat, 5 open hat, 6 tom/808, 7 perc, 8 cymbal.
        v.push_back(kit("Init 808 Kit",
            { g(C::Kick, 1, .35f, .5f), g(C::Snare, 1, .5f, .4f), g(C::Clap, 1), g(C::ClosedHat, 1, .5f, .3f),
              g(C::OpenHat, 1, .5f, .4f), g(C::Bass808, 1, .3f, .6f), g(C::Perc, 1), g(C::Cymbal, 1) },
            { "X.......X.......", "....X.......X...", "................", "x.x.x.x.x.x.x.x.",
              "................", "................", "................", "................" }));
        v.push_back(kit("Trap Night",
            { g(C::Kick, 12, .3f, .35f, -1, -1, .4f), g(C::Snare, 7, .6f, .3f, .7f), g(C::Clap, 4, -1, .35f), g(C::ClosedHat, 9, .55f, .2f, .8f),
              g(C::OpenHat, 3, .5f, .35f), g(C::Bass808, 5, .25f, .75f, -1, -1, .5f), g(C::Perc, 21, .7f, .2f), g(C::Cymbal, 2) },
            { "X.....x...x.....", "........X.......", "........x.......", "x.xxx.x.x.xxx-xX",
              ".......o........", "X.....x...x.....", ".....-.......-..", "................" }));
        v.push_back(kit("Burial 2-Step",
            { g(C::Kick, 31, .45f, .3f), g(C::Snare, 18, .45f, .55f, .35f, .8f), g(C::Clap, 9, -1, .6f, .3f), g(C::ClosedHat, 14, .4f, .35f, .45f, .8f),
              g(C::OpenHat, 8, .4f, .3f, .4f), g(C::Tom, 6, .3f, .4f), g(C::Perc, 13, .35f, .25f, .3f), g(C::Cymbal, 11, .4f, .7f, .3f) },
            { "X......x..x.....", "....X.......X...", "....o.......o..-", "o-x-o-x-o-x-o-xo",
              "......o.......o.", "...........-....", "...-.....-...-..", "X..............." }, 0.55f));
        v.push_back(kit("Purity Ring Pulse",
            { g(C::Kick, 44, .5f, .45f, -1, -1, .3f), g(C::Snare, 23, .55f, .35f, .6f), g(C::Clap, 17, -1, .4f, .6f), g(C::ClosedHat, 21, .6f, .25f, .7f),
              g(C::OpenHat, 15, .6f, .35f, .7f), g(C::Bass808, 9, .4f, .55f), g(C::Perc, 33, .8f, .15f, .7f), g(C::Cymbal, 6) },
            { "X.......X..x....", "........X.......", "........X.......", "..x...x...x...xx",
              "..............o.", "X.......X..x....", ".x.....x.x....x.", "X..............." }));
        v.push_back(kit("Boom Bap Dust",
            { g(C::Kick, 52, .55f, .4f, -1, -1, .5f), g(C::Snare, 31, .4f, .45f, .4f, .9f, .4f), g(C::Clap, 22), g(C::ClosedHat, 27, .4f, .3f, .4f),
              g(C::OpenHat, 19, .4f, .3f, .4f), g(C::Tom, 14, .45f), g(C::Perc, 41, .4f, .3f, .4f), g(C::Cymbal, 13, .4f, .5f) },
            { "X.........X..x..", "....X.......X...", "................", "x.x.x.x.x.x.x.o.",
              "..............o.", "................", ".......-.......-", "................" }, 0.35f));
        v.push_back(kit("House Basics",
            { g(C::Kick, 61, .5f, .45f), g(C::Snare, 37, .5f, .35f), g(C::Clap, 28, -1, .45f, .5f), g(C::ClosedHat, 33, .5f, .2f, .6f),
              g(C::OpenHat, 25, .5f, .4f, .6f), g(C::Tom, 18, .5f), g(C::Perc, 47, .6f, .2f), g(C::Cymbal, 17) },
            { "X...X...X...X...", "................", "....X.......X...", "xx.xxx.xxx.xxx.x",
              "..X...X...X...X.", "................", "...-...-...-..-.", "X..............." }));
        v.push_back(kit("Breakbeat Tin",
            { g(C::Kick, 71, .5f, .3f, -1, -1, .3f), g(C::Snare, 43, .55f, .3f, .7f, .7f, .3f), g(C::Clap, 33), g(C::ClosedHat, 39, .5f, .25f, .6f),
              g(C::OpenHat, 31, .5f, .3f), g(C::Tom, 22, .4f, .35f), g(C::Perc, 53), g(C::Cymbal, 21, .5f, .5f) },
            { "X.X.......XX....", "....X..-.-..X..-", "................", "x.x.x.x.x.x.x.x.",
              "................", "..............-o", "................", "X..............." }, 0.15f));
        v.push_back(kit("Grimes Glitch",
            { g(C::Kick, 83, .4f, .25f, -1, -1, .7f), g(C::Snare, 51, .7f, .2f, .8f, .6f, .6f), g(C::Clap, 41, -1, .25f, .8f), g(C::ClosedHat, 45, .7f, .1f, .9f),
              g(C::OpenHat, 37, .7f, .25f, .9f), g(C::Tom, 27, .7f, .2f), g(C::Perc, 61, .9f, .1f, .8f, -1, .6f), g(C::Cymbal, 25, .6f, .3f) },
            { "X..x..X...x.X...", "....X.......X.xx", "...........x....", "xxxxXxxxxxxxXxxx",
              "......o.........", "..-.....-..-....", "-.-.--.-.-..--.-", "................" }));
        v.push_back(kit("Minimal Clicks",
            { g(C::Kick, 91, .45f, .2f), g(C::Snare, 57, .6f, .15f, .8f, .4f), g(C::Clap, 47, -1, .2f, .7f), g(C::ClosedHat, 51, .6f, .05f, .9f, .3f),
              g(C::OpenHat, 43, .6f, .2f), g(C::Tom, 31, .6f, .15f), g(C::Perc, 71, .85f, .05f, .9f), g(C::Cymbal, 29, .5f, .2f) },
            { "X...X...X...X...", "................", "............o...", "..x...x...x...x.",
              "................", ".......-......-.", "-..-.-..-..-.-..", "................" }));
        v.push_back(kit("Lo-fi Bedroom",
            { g(C::Kick, 101, .5f, .35f, .2f, -1, .3f), g(C::Snare, 63, .4f, .4f, .2f, .8f), g(C::Clap, 51, -1, .5f, .2f), g(C::ClosedHat, 57, .3f, .3f, .2f, .9f),
              g(C::OpenHat, 49, .3f, .3f, .2f), g(C::Tom, 35, .35f, .5f), g(C::Perc, 81, .35f, .3f, .2f), g(C::Cymbal, 33, .3f, .5f, .2f) },
            { "X......x..X.....", "....X.......X...", "................", "x-x-x-x-x-x-x-x-",
              "................", "................", "......-.......-.", "................" }, 0.45f));
        v.push_back(kit("Halftime Haze",
            { g(C::Kick, 111, .4f, .5f), g(C::Snare, 71, .45f, .6f, .4f, .8f), g(C::Clap, 57, -1, .6f, .4f), g(C::ClosedHat, 63, .5f, .3f, .5f),
              g(C::OpenHat, 55, .5f, .5f, .5f), g(C::Bass808, 13, .35f, .8f), g(C::Perc, 91, .6f, .3f), g(C::Cymbal, 37, .5f, .8f, .4f) },
            { "X.........x.....", "................", "........X.......", "x...x...x...x.x.",
              "......o.........", "X.........x.....", "...-.......-....", "X..............." }, 0.2f));
        v.push_back(kit("Bedroom Pop Kit",
            { g(C::Kick, 121, .5f, .4f), g(C::Snare, 77, .5f, .4f, .5f), g(C::Clap, 61, -1, .4f, .5f), g(C::ClosedHat, 69, .5f, .3f, .5f),
              g(C::OpenHat, 61, .5f, .4f, .5f), g(C::Tom, 41, .5f, .45f), g(C::Perc, 101, .5f, .3f, .5f), g(C::Cymbal, 41, .5f, .6f) },
            { "X.....X.X.......", "....X.......X...", "....o.......o...", "x.x.x.x.x.x.x.x.",
              "..............o.", ".............-.-", "..-.......-.....", "X..............." }, 0.1f));
        // Slightly lower closed-hat decay on all kits is set per pad above; tune adjustments here.
        v[1].tune[5] = -2.0f; v[3].tune[6] = 5.0f; v[7].tune[6] = 7.0f; v[2].filter[3] = -0.25f; v[9].filter[3] = -0.35f; v[9].filter[1] = -0.2f;
        return v;
    }();
    return kits;
}
} // namespace sm
