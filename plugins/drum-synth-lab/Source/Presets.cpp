#include "Presets.h"
#include <algorithm>

namespace dsl
{
namespace
{
// One slot: model, note, tune, decay, punch, sweep, tone, click, noise, drive, level, pan, choke
struct S
{
    int model, note;
    float tune, decay, punch, sweep, tone, click, noise, drive, level, pan;
    int choke;
};

using Values = std::vector<std::pair<std::string, float>>;

Preset kit(const std::string& name, const std::string& cat, const std::vector<S>& slots, const Values& globals = {})
{
    Preset p { name, cat, {} };
    for (size_t i = 0; i < slots.size() && i < (size_t) kNumSlots; ++i)
    {
        const auto& s = slots[i];
        const std::string k = "s" + std::to_string(i + 1) + "_";
        p.values.push_back({ k + "model", (float) s.model });
        p.values.push_back({ k + "note", (float) s.note });
        p.values.push_back({ k + "tune", s.tune });
        p.values.push_back({ k + "decay", s.decay });
        p.values.push_back({ k + "punch", s.punch });
        p.values.push_back({ k + "sweep", s.sweep });
        p.values.push_back({ k + "tone", s.tone });
        p.values.push_back({ k + "click", s.click });
        p.values.push_back({ k + "noise", s.noise });
        p.values.push_back({ k + "drive", s.drive });
        p.values.push_back({ k + "level", s.level });
        p.values.push_back({ k + "pan", s.pan });
        p.values.push_back({ k + "choke", (float) s.choke });
    }
    // kits are drum kits unless they say which slot plays chromatically
    bool hasChromatic = false;
    for (const auto& g : globals) hasChromatic = hasChromatic || g.first == "chromatic";
    if (!hasChromatic) p.values.push_back({ "chromatic", 0.0f });
    for (const auto& g : globals) p.values.push_back(g);
    return p;
}

// common slots
const S closedHat808 { M_HAT, 42, 0, 55, 60, 40, 10, 20, 10, 0, -9, -12, 1 };
const S openHat808 { M_HAT, 46, 0, 480, 40, 40, 10, 20, 10, 0, -10, -12, 1 };
const S closedHat909 { M_HAT, 42, 3, 45, 80, 40, 40, 35, 55, 0, -9, -10, 1 };
const S openHat909 { M_HAT, 46, 3, 380, 60, 40, 40, 35, 55, 0, -10, -10, 1 };
} // namespace

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        kit("Init Lab", "Init", {
            { M_KICK, 36, 0, 450, 50, 40, 0, 30, 20, 0, 0, 0, 0 },
            { M_SNARE909, 38, 0, 220, 50, 40, 10, 30, 20, 0, -2, 0, 0 },
            { M_CLAP, 39, 0, 260, 50, 40, 0, 30, 20, 0, -3, 6, 0 },
            { M_HAT, 42, 0, 60, 50, 40, 20, 30, 20, 0, -8, -15, 1 },
            { M_HAT, 46, 0, 420, 50, 40, 20, 30, 20, 0, -9, -15, 1 },
            { M_TOM, 45, 0, 380, 50, 40, 0, 30, 20, 0, -4, 20, 0 },
            { M_COWBELL, 56, 0, 220, 50, 40, 0, 30, 20, 0, -10, 25, 0 },
            { M_LOGDRUM, 47, 0, 500, 50, 40, 0, 30, 20, 0, -3, 0, 0 } },
            { { "chromatic", 8 } }),

        kit("808 Classic", "Analog", {
            { M_KICK808, 36, 0, 900, 30, 30, 0, 25, 0, 0, 0, 0, 0 },
            { M_SNARE808, 38, 0, 200, 40, 20, 0, 30, 45, 0, -3, 0, 0 },
            { M_CLAP, 39, 0, 300, 60, 40, 0, 20, 10, 0, -4, 5, 0 },
            closedHat808, openHat808,
            { M_TOM, 45, 0, 420, 30, 60, -20, 10, 0, 0, -4, 20, 0 },
            { M_COWBELL, 56, 0, 250, 50, 40, 0, 10, 0, 0, -10, 25, 0 },
            { M_CLAVE, 75, 0, 120, 30, 20, 0, 10, 0, 0, -10, -25, 0 } }),

        kit("909 Classic", "Analog", {
            { M_KICK909, 36, 0, 420, 65, 22, 10, 45, 25, 10, 0, 0, 0 },
            { M_SNARE909, 38, 0, 240, 55, 25, 15, 40, 55, 0, -2, 0, 0 },
            { M_CLAP, 39, 0, 320, 70, 44, 15, 35, 20, 0, -3, 6, 0 },
            closedHat909, openHat909,
            { M_TOM, 45, 2, 360, 45, 50, 10, 30, 15, 0, -4, 20, 0 },
            { M_RIM, 37, 0, 90, 30, 20, 20, 40, 10, 0, -8, -20, 0 },
            { M_HAT, 49, -10, 1400, 30, 40, 30, 30, 70, 0, -12, 25, 0 } }),

        kit("Kick Lab: Techno Rumble", "Kick Lab", {
            { M_KICK, 36, -2, 700, 65, 30, 30, 50, 15, 35, 0, 0, 0 },
            { M_KICK, 35, -2, 1600, 20, 80, -60, 0, 0, 55, -8, 0, 0 },
            { M_CLAP, 39, -3, 380, 70, 50, -10, 20, 25, 10, -6, 0, 0 },
            closedHat909, openHat909,
            { M_RIM, 37, -2, 120, 60, 20, 10, 50, 0, 20, -9, -20, 0 },
            { M_TOM, 45, -5, 500, 60, 40, -20, 20, 10, 30, -6, 15, 0 },
            { M_CLAVE, 75, -5, 100, 20, 20, -20, 10, 0, 0, -12, 25, 0 } },
            { { "comp", 45 }, { "drive", 25 } }),

        kit("Kick Lab: Hard Techno", "Kick Lab", {
            { M_KICK909, 36, 1, 520, 90, 14, 60, 80, 35, 85, -2, 0, 0 },
            { M_SNARE909, 38, 0, 200, 70, 20, 30, 60, 70, 45, -4, 0, 0 },
            { M_CLAP, 39, 0, 300, 90, 30, 30, 50, 30, 50, -5, 0, 0 },
            closedHat909, openHat909,
            { M_RIM, 37, 3, 70, 90, 20, 40, 70, 20, 60, -9, -20, 0 },
            { M_KICK, 35, 0, 220, 100, 8, 80, 100, 50, 100, -8, 0, 0 },
            { M_HAT, 49, -6, 1600, 40, 40, 50, 40, 85, 20, -12, 25, 0 } },
            { { "comp", 70 }, { "drive", 45 }, { "output", -6 } }),

        kit("Kick Lab: House Thump", "Kick Lab", {
            { M_KICK, 36, 1, 380, 45, 35, 10, 45, 10, 15, 0, 0, 0 },
            { M_SNARE808, 38, 2, 180, 40, 20, 20, 35, 55, 0, -4, 0, 0 },
            { M_CLAP, 39, 0, 340, 60, 40, 10, 30, 15, 0, -3, 0, 0 },
            closedHat909, openHat909,
            { M_TOM, 45, 0, 300, 40, 50, 0, 25, 10, 0, -5, 20, 0 },
            { M_COWBELL, 56, 0, 200, 60, 40, 10, 20, 0, 0, -12, 25, 0 },
            { M_RIM, 37, 0, 80, 30, 20, 0, 30, 0, 0, -9, -20, 0 } },
            { { "comp", 30 } }),

        kit("Trap 808 Boom", "Hip-Hop", {
            { M_KICK808, 36, 0, 2400, 35, 25, 30, 30, 0, 30, 0, 0, 0 },
            { M_KICK, 35, 4, 220, 70, 15, 40, 70, 20, 20, -4, 0, 0 },
            { M_CLAP, 39, 2, 280, 80, 30, 25, 45, 15, 10, -3, 0, 0 },
            { M_HAT, 42, 5, 40, 90, 40, 50, 30, 40, 0, -9, -8, 1 },
            { M_HAT, 46, 5, 300, 60, 40, 50, 30, 40, 0, -11, -8, 1 },
            { M_SNARE808, 38, 3, 160, 40, 20, 40, 40, 60, 10, -4, 0, 0 },
            { M_RIM, 37, 0, 80, 40, 20, 30, 40, 0, 0, -9, 20, 0 },
            { M_TOM, 45, 0, 600, 40, 40, 0, 20, 0, 0, -6, 15, 0 } },
            { { "chromatic", 1 }, { "comp", 35 }, { "drive", 15 } }),

        kit("Drill 808 Glide", "Hip-Hop", {
            { M_KICK808, 36, -2, 2800, 20, 25, 45, 35, 0, 45, 0, 0, 0 },
            { M_KICK, 35, 3, 180, 80, 12, 50, 80, 20, 30, -4, 0, 0 },
            { M_SNARE808, 38, 5, 170, 50, 20, 40, 50, 65, 15, -3, 0, 0 },
            { M_HAT, 42, 6, 35, 95, 40, 55, 35, 45, 0, -10, -10, 1 },
            { M_HAT, 46, 6, 260, 60, 40, 55, 35, 45, 0, -12, -10, 1 },
            { M_CLAP, 39, 3, 260, 80, 30, 25, 40, 20, 10, -4, 0, 0 },
            { M_RIM, 37, 2, 70, 50, 20, 40, 60, 0, 0, -9, 20, 0 },
            { M_TOM, 45, -3, 700, 40, 50, -10, 15, 0, 10, -6, 15, 0 } },
            { { "chromatic", 1 }, { "glide", 90 }, { "comp", 35 }, { "drive", 20 } }),

        kit("Amapiano Log Drums", "Afro", {
            { M_KICK, 36, -1, 420, 40, 40, 0, 35, 5, 10, 0, 0, 0 },
            { M_LOGDRUM, 47, 0, 650, 55, 35, 10, 35, 10, 15, -2, 0, 0 },
            { M_CLAP, 39, 0, 300, 50, 50, -10, 25, 20, 0, -5, 0, 0 },
            { M_HAT, 42, 2, 45, 60, 40, 20, 20, 50, 0, -11, -15, 1 },
            { M_HAT, 46, 2, 300, 40, 40, 20, 20, 50, 0, -12, -15, 1 },
            { M_RIM, 37, 0, 110, 30, 20, 30, 40, 0, 0, -9, 20, 0 },
            { M_COWBELL, 56, 2, 150, 70, 40, 10, 20, 0, 0, -13, 30, 0 },
            { M_CLAVE, 75, 0, 90, 20, 20, 10, 20, 0, 0, -10, -30, 0 } },
            { { "chromatic", 2 }, { "glide", 30 }, { "comp", 30 } }),

        kit("Private School Log", "Afro", {
            { M_KICK, 36, 0, 360, 45, 35, 0, 40, 10, 10, 0, 0, 0 },
            { M_LOGDRUM, 47, -3, 900, 75, 50, 40, 25, 0, 35, -2, 0, 0 },
            { M_SNARE808, 38, 4, 150, 30, 20, 20, 30, 60, 0, -6, 0, 0 },
            { M_HAT, 42, 3, 40, 60, 40, 30, 20, 50, 0, -12, -15, 1 },
            { M_HAT, 46, 3, 260, 40, 40, 30, 20, 50, 0, -13, -15, 1 },
            { M_TOM, 45, 5, 250, 30, 40, 10, 30, 0, 0, -8, 20, 0 },
            { M_RIM, 37, 3, 90, 30, 20, 40, 40, 0, 0, -10, -20, 0 },
            { M_CLAVE, 75, 2, 80, 20, 20, 30, 20, 0, 0, -11, 30, 0 } },
            { { "chromatic", 2 }, { "glide", 60 }, { "comp", 30 } }),

        kit("Gqom Tribal", "Afro", {
            { M_KICK909, 36, -3, 650, 55, 30, 0, 40, 20, 40, 0, 0, 0 },
            { M_TOM, 45, -5, 600, 70, 40, 10, 40, 10, 30, -3, -20, 0 },
            { M_TOM, 47, 0, 500, 70, 35, 10, 40, 10, 30, -3, 20, 0 },
            closedHat909, openHat909,
            { M_RIM, 37, -2, 160, 60, 20, 0, 50, 10, 20, -7, 0, 0 },
            { M_CLAP, 39, -2, 500, 60, 60, -20, 20, 20, 20, -6, 0, 0 },
            { M_LOGDRUM, 48, -7, 700, 50, 40, -20, 20, 0, 20, -4, 0, 0 } },
            { { "comp", 45 }, { "drive", 20 } }),

        kit("Electro Machine", "Analog", {
            { M_KICK808, 36, 2, 700, 55, 20, 30, 50, 10, 30, 0, 0, 0 },
            { M_SNARE808, 38, 0, 230, 60, 20, 30, 50, 70, 20, -3, 0, 0 },
            { M_CLAP, 39, 0, 420, 70, 50, 30, 40, 20, 10, -4, 0, 0 },
            closedHat808, openHat808,
            { M_TOM, 45, 4, 300, 70, 20, 30, 40, 0, 10, -5, 25, 0 },
            { M_COWBELL, 56, 0, 300, 50, 40, 0, 20, 0, 20, -10, -25, 0 },
            { M_CLAVE, 75, 0, 120, 40, 20, 20, 20, 0, 0, -10, 25, 0 } },
            { { "comp", 30 }, { "drive", 15 } }),

        kit("UK Garage Skippy", "House", {
            { M_KICK, 36, 2, 300, 50, 25, 20, 50, 15, 10, 0, 0, 0 },
            { M_SNARE909, 38, 4, 180, 60, 20, 40, 50, 60, 0, -3, 0, 0 },
            { M_RIM, 37, 3, 70, 40, 20, 40, 60, 0, 0, -6, -15, 0 },
            closedHat909, openHat909,
            { M_CLAP, 39, 2, 240, 60, 35, 20, 40, 20, 0, -5, 10, 0 },
            { M_KICK808, 35, 0, 1500, 20, 30, 20, 10, 0, 20, -4, 0, 0 },
            { M_CLAVE, 75, 3, 80, 30, 20, 20, 30, 0, 0, -10, 25, 0 } },
            { { "chromatic", 7 }, { "glide", 40 }, { "comp", 35 } }),

        kit("Minimal Clicks", "Minimal", {
            { M_KICK, 36, 3, 220, 30, 20, 20, 60, 5, 0, 0, 0, 0 },
            { M_RIM, 37, 6, 60, 20, 20, 60, 80, 0, 0, -6, -20, 0 },
            { M_CLAVE, 38, 4, 70, 30, 20, 30, 60, 0, 0, -8, 15, 0 },
            { M_HAT, 42, 8, 25, 90, 40, 70, 60, 80, 0, -12, -20, 1 },
            { M_HAT, 46, 8, 180, 60, 40, 70, 60, 80, 0, -13, -20, 1 },
            { M_RIM, 39, -5, 120, 60, 20, -40, 60, 30, 20, -8, 25, 0 },
            { M_TOM, 45, 12, 120, 40, 20, 30, 60, 0, 0, -8, 30, 0 },
            { M_COWBELL, 56, 5, 90, 90, 40, 20, 40, 0, 0, -14, -30, 0 } },
            { { "comp", 25 } }),

        kit("Lo-Fi Dusty Machine", "Lo-fi", {
            { M_KICK808, 36, -1, 500, 25, 30, -60, 15, 20, 25, 0, 0, 0 },
            { M_SNARE808, 38, -2, 220, 30, 20, -50, 20, 50, 30, -3, 0, 0 },
            { M_CLAP, 39, -3, 300, 50, 50, -60, 10, 30, 20, -5, 0, 0 },
            { M_HAT, 42, -4, 60, 40, 40, -60, 10, 60, 20, -11, -10, 1 },
            { M_HAT, 46, -4, 380, 30, 40, -60, 10, 60, 20, -12, -10, 1 },
            { M_TOM, 45, -3, 380, 30, 50, -40, 10, 10, 20, -6, 15, 0 },
            { M_RIM, 37, -4, 100, 30, 20, -40, 30, 20, 20, -9, 20, 0 },
            { M_COWBELL, 56, -5, 200, 40, 40, -50, 10, 10, 20, -12, -20, 0 } },
            { { "comp", 50 }, { "drive", 35 }, { "output", -4 } }),

        kit("Hyperpop Blown Out", "Pop", {
            { M_KICK909, 36, 3, 400, 85, 18, 70, 80, 30, 95, -3, 0, 0 },
            { M_SNARE909, 38, 6, 200, 70, 20, 60, 70, 70, 80, -5, 0, 0 },
            { M_CLAP, 39, 5, 300, 90, 30, 50, 60, 40, 80, -6, 0, 0 },
            { M_HAT, 42, 8, 40, 90, 40, 70, 50, 50, 50, -12, -15, 1 },
            { M_HAT, 46, 8, 300, 70, 40, 70, 50, 50, 50, -13, -15, 1 },
            { M_KICK808, 35, 0, 2000, 30, 30, 60, 30, 0, 90, -6, 0, 0 },
            { M_RIM, 37, 7, 80, 90, 20, 60, 70, 20, 80, -10, 20, 0 },
            { M_COWBELL, 56, 7, 180, 80, 40, 40, 30, 0, 60, -14, -20, 0 } },
            { { "chromatic", 6 }, { "comp", 75 }, { "drive", 55 }, { "output", -7 } }),

        kit("Afro Percussion", "Afro", {
            { M_TOM, 36, -6, 400, 40, 50, -20, 30, 10, 0, -2, 0, 0 },
            { M_TOM, 41, 3, 260, 50, 40, 10, 50, 5, 0, -4, -30, 0 },
            { M_TOM, 43, 7, 220, 50, 40, 20, 50, 5, 0, -4, 30, 0 },
            { M_COWBELL, 56, 0, 260, 50, 40, 10, 30, 0, 0, -9, -20, 0 },
            { M_COWBELL, 58, 5, 220, 50, 40, 10, 30, 0, 0, -10, 20, 0 },
            { M_CLAVE, 75, 0, 100, 30, 20, 20, 30, 0, 0, -8, -40, 0 },
            { M_RIM, 37, -3, 120, 30, 20, 0, 30, 10, 0, -8, 40, 0 },
            { M_LOGDRUM, 47, 0, 450, 40, 30, 0, 40, 5, 0, -4, 0, 0 } },
            { { "comp", 20 } }),

        kit("Cinematic Deep Toms", "Cinematic", {
            { M_KICK, 36, -6, 1800, 30, 90, -40, 20, 30, 30, 0, 0, 0 },
            { M_TOM, 41, -8, 1600, 40, 120, -30, 30, 30, 20, -2, -30, 0 },
            { M_TOM, 43, -5, 1400, 40, 110, -30, 30, 30, 20, -2, 0, 0 },
            { M_TOM, 45, -2, 1200, 40, 100, -30, 30, 30, 20, -2, 30, 0 },
            { M_CLAP, 39, -10, 1200, 60, 80, -40, 10, 40, 20, -6, 0, 0 },
            { M_HAT, 49, -18, 3500, 20, 40, -30, 10, 80, 10, -12, 0, 0 },
            { M_KICK808, 35, -5, 3500, 40, 120, -20, 10, 0, 40, -4, 0, 0 },
            { M_RIM, 37, -10, 300, 60, 20, -50, 30, 30, 30, -8, 0, 0 } },
            { { "comp", 40 }, { "drive", 20 } }),
    };
    return p;
}

std::vector<float> presetValues(const Preset& p)
{
    auto v = defaultValues();
    const auto& defs = paramDefs();
    for (const auto& kv : p.values)
    {
        const int i = paramIndex(kv.first);
        if (i >= 0) v[(size_t) i] = std::clamp(kv.second, defs[(size_t) i].min, defs[(size_t) i].max);
    }
    return v;
}
} // namespace dsl
