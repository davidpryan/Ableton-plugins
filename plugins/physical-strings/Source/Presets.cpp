#include "Presets.h"
#include <algorithm>

namespace ps
{
const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        // Music box
        { "Music Box", "Music Box", {} },
        { "Lullaby Box", "Music Box", { { "hardness", 35 }, { "character", 45 }, { "drift", 18 }, { "reverb", 35 }, { "tone", -15 } } },
        { "Antique Cylinder", "Music Box", { { "character", 70 }, { "drift", 40 }, { "noise", 55 }, { "body", 80 }, { "tone", -25 }, { "reverb", 20 } } },
        { "Glass Comb", "Music Box", { { "hardness", 80 }, { "position", 55 }, { "damping", 15 }, { "decay", 160 }, { "character", 25 }, { "reverb", 45 }, { "roomsize", 70 } } },
        { "Haunted Box", "Music Box", { { "character", 90 }, { "drift", 75 }, { "decay", 220 }, { "reverb", 65 }, { "roomsize", 90 }, { "tone", -30 } } },
        { "Tiny Box Close", "Music Box", { { "body", 20 }, { "reverb", 5 }, { "noise", 45 }, { "width", 70 } } },
        // Kalimba
        { "Kalimba", "Kalimba", { { "model", M_Kalimba } } },
        { "Kalimba Buzz", "Kalimba", { { "model", M_Kalimba }, { "character", 75 }, { "body", 70 } } },
        { "Mbira Box", "Kalimba", { { "model", M_Kalimba }, { "character", 55 }, { "body", 90 }, { "hardness", 60 }, { "decay", 130 } } },
        { "Soft Thumb", "Kalimba", { { "model", M_Kalimba }, { "hardness", 25 }, { "character", 0 }, { "tone", -20 }, { "reverb", 30 } } },
        { "Bright Tines", "Kalimba", { { "model", M_Kalimba }, { "hardness", 85 }, { "position", 55 }, { "damping", 20 }, { "character", 10 }, { "reverb", 30 } } },
        { "Lo-fi Kalimba", "Kalimba", { { "model", M_Kalimba }, { "drift", 45 }, { "tone", -40 }, { "character", 35 }, { "width", 60 } } },
        // Harp
        { "Concert Harp", "Harp", { { "model", M_Harp }, { "character", 10 }, { "reverb", 35 }, { "roomsize", 65 } } },
        { "Celtic Wire Harp", "Harp", { { "model", M_Harp }, { "character", 80 }, { "hardness", 70 }, { "damping", 20 }, { "decay", 150 }, { "reverb", 30 } } },
        { "Soft Gut Harp", "Harp", { { "model", M_Harp }, { "character", 0 }, { "hardness", 25 }, { "damping", 60 }, { "position", 40 }, { "tone", -15 } } },
        { "Harp Glissando Hall", "Harp", { { "model", M_Harp }, { "character", 20 }, { "reverb", 70 }, { "roomsize", 95 }, { "spread", 80 } } },
        { "Harp Muted", "Harp", { { "model", M_Harp }, { "release", 180 }, { "damping", 70 }, { "decay", 40 }, { "position", 12 } } },
        { "Lyre", "Harp", { { "model", M_Harp }, { "character", 45 }, { "body", 85 }, { "position", 15 }, { "hardness", 60 }, { "reverb", 20 } } },
        // Marimba
        { "Marimba", "Marimba", { { "model", M_Marimba }, { "character", 60 }, { "position", 10 }, { "release", 1500 } } },
        { "Soft Yarn Marimba", "Marimba", { { "model", M_Marimba }, { "character", 70 }, { "hardness", 20 }, { "position", 5 }, { "release", 1500 }, { "reverb", 30 } } },
        { "Hard Mallet Marimba", "Marimba", { { "model", M_Marimba }, { "character", 55 }, { "hardness", 85 }, { "position", 25 }, { "noise", 50 }, { "release", 1200 } } },
        { "Bass Marimba", "Marimba", { { "model", M_Marimba }, { "character", 90 }, { "hardness", 35 }, { "decay", 180 }, { "tone", -15 } } },
        { "Woodblock Bars", "Marimba", { { "model", M_Marimba }, { "character", 0 }, { "decay", 30 }, { "hardness", 80 }, { "noise", 60 }, { "position", 40 } } },
        { "Balafon", "Marimba", { { "model", M_Marimba }, { "character", 85 }, { "damping", 25 }, { "hardness", 65 }, { "noise", 55 }, { "body", 80 } } },
        // Tanpura
        { "Tanpura Drone Pa", "Tanpura", { { "model", M_Tanpura }, { "drone", 1 }, { "character", 70 }, { "reverb", 30 } } },
        { "Tanpura Drone Ma", "Tanpura", { { "model", M_Tanpura }, { "drone", 1 }, { "dronetuning", 1 }, { "character", 70 }, { "reverb", 30 } } },
        { "Tanpura Drone Ni", "Tanpura", { { "model", M_Tanpura }, { "drone", 1 }, { "dronetuning", 2 }, { "character", 75 }, { "reverb", 35 } } },
        { "Slow Tanpura Meditation", "Tanpura", { { "model", M_Tanpura }, { "drone", 1 }, { "dronerate", 6.5f }, { "character", 85 }, { "reverb", 55 }, { "roomsize", 80 } } },
        { "Tanpura Played", "Tanpura", { { "model", M_Tanpura }, { "character", 65 } } },
        { "Plain String Drone", "Tanpura", { { "model", M_Tanpura }, { "drone", 1 }, { "character", 0 }, { "damping", 30 } } },
        // Drones on other instruments
        { "Harp Drone", "Drones", { { "model", M_Harp }, { "drone", 1 }, { "dronerate", 4.0f }, { "reverb", 50 }, { "roomsize", 80 } } },
        { "Music Box Drone", "Drones", { { "model", M_MusicBox }, { "drone", 1 }, { "dronetuning", 3 }, { "dronerate", 2.5f }, { "character", 50 }, { "reverb", 50 } } },
        { "Kalimba Pulse", "Drones", { { "model", M_Kalimba }, { "drone", 1 }, { "dronerate", 2.0f }, { "character", 40 } } },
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
        if (i >= 0) v[(size_t) i] = std::min(defs[(size_t) i].max, std::max(defs[(size_t) i].min, kv.second));
    }
    return v;
}
} // namespace ps
