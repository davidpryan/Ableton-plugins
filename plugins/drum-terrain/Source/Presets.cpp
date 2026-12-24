#include "Presets.h"

namespace dtp {
namespace {
struct Factory {
    const char* name;
    int map, x, y, rate, length, swing;
    int density[4], accent, random[4], echo[4];   // percentages
};
constexpr Factory kFactory[] = {
    { "First Survey",      0,  20,  20, 3, 64, 50, { 50, 50, 50, 40 }, 50, { 0, 0, 0, 0 },     { 0, 0, 0, 0 } },
    { "Press Line",        0,   0,  35, 3, 16, 50, { 45, 40, 70, 20 }, 70, { 0, 0, 0, 0 },     { 0, 0, 0, 0 } },
    { "Night Shift",       0,  65,  25, 3, 64, 54, { 60, 45, 60, 45 }, 60, { 0, 0, 15, 10 },   { 0, 0, 30, 0 } },
    { "Molten Roll",       0,  80,  85, 3, 32, 52, { 65, 65, 85, 55 }, 65, { 5, 10, 20, 20 },  { 0, 35, 0, 0 } },
    { "Harbour Funk",      1,  35,  30, 3, 64, 57, { 55, 50, 60, 35 }, 65, { 0, 0, 0, 0 },     { 0, 30, 0, 0 } },
    { "Loose Planks",      1,  75,  65, 3, 64, 60, { 60, 55, 65, 45 }, 75, { 10, 15, 25, 20 }, { 25, 35, 0, 0 } },
    { "Spray and Foam",    1,  90,  90, 3, 32, 50, { 70, 65, 80, 50 }, 55, { 20, 20, 30, 30 }, { 0, 40, 0, 25 } },
    { "Waning Light",      2,  15,  10, 3, 64, 50, { 50, 40, 55, 20 }, 55, { 0, 0, 0, 0 },     { 0, 0, 0, 0 } },
    { "Silver Triplets",   2,  50,  45, 4, 48, 50, { 50, 40, 75, 25 }, 60, { 0, 0, 20, 0 },    { 0, 0, 0, 0 } },
    { "Low Orbit",         2,  70,  30, 3, 64, 50, { 65, 45, 85, 35 }, 70, { 10, 0, 30, 15 },  { 30, 0, 0, 0 } },
    { "Rock Pool",         3,  20,  25, 3, 32, 50, { 50, 50, 55, 55 }, 60, { 0, 0, 0, 0 },     { 0, 0, 0, 0 } },
    { "Salt Clave",        3,  55,  40, 3, 64, 55, { 55, 55, 60, 65 }, 70, { 0, 5, 10, 10 },   { 0, 0, 0, 40 } },
    { "Spring Tide",       3,  85,  80, 3, 64, 53, { 65, 60, 75, 75 }, 65, { 10, 15, 15, 25 }, { 0, 30, 0, 30 } },
    { "Sparse Cartography",1,  50,  50, 0, 64, 50, { 30, 30, 45, 25 }, 80, { 25, 25, 25, 35 }, { 0, 0, 0, 0 } },
};
constexpr int kCount = (int) (sizeof(kFactory) / sizeof(kFactory[0]));
} // namespace

int numFactory() { return kCount; }
juce::String factoryName(int i) { return kFactory[juce::jlimit(0, kCount - 1, i)].name; }

std::vector<std::pair<juce::String, float>> factoryValues(int index) {
    const auto& f = kFactory[juce::jlimit(0, kCount - 1, index)];
    std::vector<std::pair<juce::String, float>> v {
        { "map", (float) f.map }, { "x", f.x / 100.f }, { "y", f.y / 100.f }, { "rate", (float) f.rate },
        { "length", (float) f.length }, { "swing", (float) f.swing } };
    for (int p = 0; p < 4; ++p) {
        const juce::String n(p + 1);
        v.push_back({ "density" + n, f.density[p] / 100.f });
        v.push_back({ "accent" + n, f.accent / 100.f });
        v.push_back({ "random" + n, f.random[p] / 100.f });
        v.push_back({ "echo" + n, f.echo[p] / 100.f });
        v.push_back({ "mute" + n, 0.f });
        v.push_back({ "lock" + n, 0.f });
    }
    return v;
}

juce::File userDirectory() {
    return juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("DrumTerrain/Presets");
}
} // namespace dtp
