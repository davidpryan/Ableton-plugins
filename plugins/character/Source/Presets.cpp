#include "Presets.h"
#include <algorithm>

namespace ch
{
const std::vector<Preset>& factoryPresets()
{
    // bands: 0 = 1 band ... 3 = 4 bands. Styles use the Style enum.
    static const std::vector<Preset> p = {
        { "Init", "Basic", {} },
        { "Gentle Tape Glue", "Bus", { { "b1_style", S_Tape }, { "b1_drive", 8 }, { "autogain", 1 }, { "b1_tone", -10 } } },
        { "Hot Tape Smear", "Bus", { { "b1_style", S_HotTape }, { "b1_drive", 18 }, { "autogain", 1 }, { "highcut", 14000 }, { "lowcut", 30 } } },
        { "Warm Tube Vocal", "Vocal", { { "b1_style", S_TubeWarm }, { "b1_drive", 12 }, { "b1_tone", 15 }, { "lowcut", 90 }, { "mix", 70 }, { "autogain", 1 } } },
        { "Triode Bass", "Bass", { { "b1_style", S_Triode }, { "b1_drive", 16 }, { "thump", 45 }, { "lowcut", 45 }, { "autogain", 1 } } },
        { "Pentode Edge", "Synth", { { "b1_style", S_Pentode }, { "b1_drive", 20 }, { "b1_tone", 20 }, { "highcut", 12000 }, { "autogain", 1 } } },
        { "Console N Drum Bus", "Drums", { { "b1_style", S_ConsoleN }, { "b1_drive", 14 }, { "thump", 30 }, { "lowcut", 35 }, { "autogain", 1 } } },
        { "Console E Air", "Mix", { { "b1_style", S_ConsoleE }, { "b1_drive", 10 }, { "b1_tone", 35 }, { "autogain", 1 } } },
        { "Transformer Weight", "Bass", { { "b1_style", S_Transformer }, { "b1_drive", 15 }, { "b1_tone", -20 }, { "autogain", 1 } } },
        { "Diode Snarl", "Drums", { { "b1_style", S_Diode }, { "b1_drive", 22 }, { "mix", 60 }, { "autogain", 1 } } },
        { "Transistor Punch", "Drums", { { "b1_style", S_Transistor }, { "b1_drive", 16 }, { "b1_tone", 10 }, { "autogain", 1 } } },
        { "Fuzz Wall", "Guitar", { { "b1_style", S_Fuzz }, { "b1_drive", 30 }, { "lowcut", 80 }, { "highcut", 9000 }, { "autogain", 1 } } },
        { "Rectified Octave", "Synth", { { "b1_style", S_Rectify }, { "b1_drive", 12 }, { "mix", 50 }, { "lowcut", 60 } } },
        { "Foldback Lead", "Synth", { { "b1_style", S_Foldback }, { "b1_drive", 18 }, { "b1_lfo", 35 }, { "lforate", 0.5f }, { "autogain", 1 } } },
        { "Crushed Drums", "Lo-fi", { { "b1_style", S_Crush }, { "b1_drive", 24 }, { "mix", 55 }, { "highcut", 9000 } } },
        { "Punished", "Extreme", { { "b1_style", S_Pentode }, { "b1_drive", 18 }, { "punish", 1 }, { "autogain", 1 }, { "highcut", 10000 }, { "mix", 80 } } },
        // multiband
        { "Master Warmth (3 band)", "Mastering", { { "bands", 2 }, { "x1", 180 }, { "x2", 4500 },
            { "b1_style", S_Transformer }, { "b1_drive", 6 }, { "b2_style", S_Tape }, { "b2_drive", 4 }, { "b3_style", S_ConsoleE }, { "b3_drive", 5 },
            { "autogain", 1 }, { "quality", 3 } } },
        { "808 Thicken (2 band)", "Bass", { { "bands", 1 }, { "x1", 150 },
            { "b1_style", S_Triode }, { "b1_drive", 18 }, { "b2_style", S_Smooth }, { "b2_drive", 0 }, { "thump", 25 }, { "autogain", 1 } } },
        { "Vocal Presence (3 band)", "Vocal", { { "bands", 2 }, { "x1", 250 }, { "x2", 3500 },
            { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "b2_style", S_TubeWarm }, { "b2_drive", 10 }, { "b3_style", S_ConsoleE }, { "b3_drive", 12 }, { "b3_mix", 60 },
            { "lowcut", 80 }, { "autogain", 1 } } },
        { "Lo-fi Top (2 band)", "Lo-fi", { { "bands", 1 }, { "x1", 2500 },
            { "b1_style", S_Tape }, { "b1_drive", 6 }, { "b2_style", S_Crush }, { "b2_drive", 26 }, { "b2_mix", 50 }, { "highcut", 11000 } } },
        { "Breathing Bass", "Bass", { { "bands", 1 }, { "x1", 200 }, { "b1_style", S_Triode }, { "b1_drive", 14 }, { "b1_lfo", 60 },
            { "lfosync", 5 }, { "b2_style", S_Tape }, { "b2_drive", 4 }, { "autogain", 1 } } },
        { "Dynamic Drums (3 band)", "Drums", { { "bands", 2 }, { "x1", 120 }, { "x2", 5000 },
            { "b1_style", S_ConsoleN }, { "b1_drive", 10 }, { "b1_dynamics", 60 }, { "b2_style", S_Transistor }, { "b2_drive", 12 }, { "b2_dynamics", -50 },
            { "b3_style", S_Tape }, { "b3_drive", 8 }, { "autogain", 1 } } },
        { "Wide Side Sizzle", "Mix", { { "bands", 1 }, { "x1", 3000 }, { "b1_style", S_Smooth }, { "b1_drive", 0 },
            { "b2_style", S_ConsoleE }, { "b2_drive", 14 }, { "b2_stereo", 2 }, { "b2_level", 2 } } },
        { "Resonant Mids (4 band)", "Synth", { { "bands", 3 }, { "x1", 150 }, { "x2", 1200 }, { "x3", 5000 },
            { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "b2_style", S_TubeWarm }, { "b2_drive", 14 }, { "b2_feedback", 55 },
            { "b3_style", S_Pentode }, { "b3_drive", 12 }, { "b3_feedback", 35 }, { "b4_style", S_Tape }, { "b4_drive", 4 }, { "autogain", 1 } } },
        { "Burial Grit", "Style", { { "bands", 1 }, { "x1", 600 }, { "b1_style", S_Tape }, { "b1_drive", 10 }, { "b1_tone", -30 },
            { "b2_style", S_Crush }, { "b2_drive", 20 }, { "b2_mix", 40 }, { "b2_lfo", 25 }, { "lforate", 0.3f }, { "lfoshape", 4 }, { "highcut", 8000 }, { "autogain", 1 } } },
        { "Grimes Synth Crunch", "Style", { { "bands", 2 }, { "x1", 200 }, { "x2", 2500 }, { "b1_style", S_Triode }, { "b1_drive", 10 },
            { "b2_style", S_Foldback }, { "b2_drive", 14 }, { "b2_mix", 70 }, { "b3_style", S_Diode }, { "b3_drive", 16 }, { "b3_tone", 20 }, { "autogain", 1 } } },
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
} // namespace ch
