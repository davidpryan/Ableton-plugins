#include "Presets.h"
#include <algorithm>

namespace ru
{
const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        // Upright
        { "Room Upright", "Upright", {} },
        { "Close Upright", "Upright", { { "mic", 5 }, { "roomsize", 25 }, { "mechanics", 45 }, { "width", 120 } } },
        { "Bright Pop Upright", "Upright", { { "hammer", 78 }, { "tone", 20 }, { "mic", 20 }, { "dynamics", 45 } } },
        { "Honky Old Upright", "Upright", { { "detune", 90 }, { "stretch", 80 }, { "hammer", 65 }, { "tone", -10 }, { "mechanics", 60 }, { "mic", 35 } } },
        { "Samia Ballad Upright", "Upright", { { "hammer", 38 }, { "mic", 48 }, { "roomsize", 55 }, { "resonance", 55 }, { "dynamics", 72 }, { "tone", -12 } } },
        { "Late Night Upright", "Upright", { { "hammer", 30 }, { "tone", -35 }, { "mic", 58 }, { "roomsize", 45 }, { "felt", 20 } } },
        { "Tape Upright", "Upright", { { "hammer", 45 }, { "drive", 28 }, { "tone", -25 }, { "detune", 55 }, { "mic", 30 } } },
        // Felt
        { "Felt Intimate", "Felt", { { "model", M_Felt }, { "mechanics", 65 }, { "pedalnoise", 55 }, { "mic", 12 }, { "roomsize", 25 } } },
        { "Felt Lullaby", "Felt", { { "model", M_Felt }, { "felt", 70 }, { "mechanics", 50 }, { "mic", 30 }, { "dynamics", 40 } } },
        { "Felt Close and Noisy", "Felt", { { "model", M_Felt }, { "felt", 40 }, { "mechanics", 95 }, { "pedalnoise", 80 }, { "mic", 0 }, { "width", 130 } } },
        { "Felt Ambient Wash", "Felt", { { "model", M_Felt }, { "felt", 55 }, { "mic", 88 }, { "roomsize", 92 }, { "decay", 160 }, { "resonance", 70 }, { "release", 900 } } },
        { "Felt Dust", "Felt", { { "model", M_Felt }, { "felt", 50 }, { "drive", 35 }, { "tone", -30 }, { "detune", 70 }, { "mechanics", 80 }, { "mic", 40 } } },
        { "Felt Soft Keys", "Felt", { { "model", M_Felt }, { "felt", 25 }, { "hammer", 55 }, { "mechanics", 40 }, { "mic", 25 } } },
        // Tine electric
        { "Tine Classic", "Electric", { { "model", M_Tine }, { "tremdepth", 30 }, { "tremrate", 4.0f }, { "mic", 15 }, { "mechanics", 25 } } },
        { "Tine Bark", "Electric", { { "model", M_Tine }, { "hammer", 88 }, { "drive", 30 }, { "dynamics", 75 }, { "mic", 10 } } },
        { "Tine Mellow Ballad", "Electric", { { "model", M_Tine }, { "hammer", 18 }, { "tone", -20 }, { "mic", 30 }, { "tremdepth", 15 } } },
        { "Tine Phased Suitcase", "Electric", { { "model", M_Tine }, { "phaser", 50 }, { "tremdepth", 45 }, { "tremrate", 5.0f }, { "hammer", 55 } } },
        { "Tine Dream Pop", "Electric", { { "model", M_Tine }, { "mic", 70 }, { "roomsize", 75 }, { "tremdepth", 25 }, { "phaser", 25 }, { "hammer", 40 } } },
        { "Glassy Tine Bells", "Electric", { { "model", M_Tine }, { "hammer", 100 }, { "dynamics", 30 }, { "velcurve", 40 }, { "mic", 45 }, { "roomsize", 60 }, { "tone", 25 } } },
        // Reed electric
        { "Reed Classic", "Electric", { { "model", M_Reed }, { "mic", 15 }, { "mechanics", 25 } } },
        { "Reed Gritty", "Electric", { { "model", M_Reed }, { "hammer", 82 }, { "drive", 45 }, { "dynamics", 70 } } },
        { "Reed Tremolo", "Electric", { { "model", M_Reed }, { "tremmode", 0 }, { "tremdepth", 50 }, { "tremrate", 5.5f }, { "hammer", 55 } } },
        { "Reed Soft Soul", "Electric", { { "model", M_Reed }, { "hammer", 25 }, { "tone", -15 }, { "mic", 35 } } },
        // Clavi
        { "Clavi Funk", "Clavi", { { "model", M_Clavi }, { "hammer", 72 }, { "release", 60 }, { "mic", 5 } } },
        { "Clavi Muted", "Clavi", { { "model", M_Clavi }, { "hammer", 25 }, { "decay", 45 }, { "release", 40 }, { "mic", 8 } } },
        { "Clavi Phased", "Clavi", { { "model", M_Clavi }, { "hammer", 60 }, { "phaser", 60 }, { "mic", 15 } } },
        { "Clavi Driven", "Clavi", { { "model", M_Clavi }, { "hammer", 85 }, { "drive", 50 }, { "tone", -10 } } },
        // User samples
        { "User Samples", "Samples", { { "model", M_Samples }, { "mic", 20 } } },
        { "User Samples in a Room", "Samples", { { "model", M_Samples }, { "mic", 60 }, { "roomsize", 60 }, { "resonance", 45 } } },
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
} // namespace ru
