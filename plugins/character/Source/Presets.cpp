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
        // wave 2: colour units (tape, tube, console, inflator, destroy) and the new band styles
        { "Studio Tape 15 ips", "Tape", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Tape }, { "tape_machine", 0 }, { "tape_speed", 2 },
            { "col_drive", 5 }, { "tape_wow", 5 }, { "tape_flutter", 8 }, { "autogain", 1 } } },
        { "Mastering Tape 30 ips", "Tape", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Tape }, { "tape_machine", 0 }, { "tape_speed", 3 },
            { "col_drive", 2 }, { "tape_bias", 15 }, { "quality", 3 }, { "autogain", 1 } } },
        { "British 4-Track Drums", "Tape", { { "b1_style", S_ConsoleN }, { "b1_drive", 6 }, { "col_type", CT_Tape }, { "tape_machine", 1 }, { "tape_speed", 2 },
            { "col_drive", 9 }, { "tape_bias", -20 }, { "tape_wow", 10 }, { "tape_flutter", 15 }, { "thump", 25 }, { "lowcut", 30 }, { "autogain", 1 } } },
        { "Valve Master Bus", "Tape", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Tape }, { "tape_machine", 2 }, { "tape_speed", 2 },
            { "col_drive", 6 }, { "tape_flutter", 10 }, { "autogain", 1 } } },
        { "Cassette Memories", "Tape", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Tape }, { "tape_machine", 3 }, { "tape_speed", 0 },
            { "col_drive", 8 }, { "tape_wow", 45 }, { "tape_flutter", 40 }, { "tape_noise", 35 }, { "highcut", 12000 }, { "autogain", 1 } } },
        { "Warped Keys", "Tape", { { "b1_style", S_Tape }, { "b1_drive", 4 }, { "col_type", CT_Tape }, { "col_pos", 0 }, { "tape_machine", 3 }, { "tape_speed", 0 },
            { "col_drive", 4 }, { "tape_wow", 90 }, { "tape_flutter", 60 }, { "tape_noise", 20 }, { "autogain", 1 } } },
        { "Tube Preamp Vocal", "Tube", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Tube }, { "tube_model", 0 }, { "col_drive", 8 },
            { "tube_sag", 30 }, { "lowcut", 80 }, { "autogain", 1 } } },
        { "Two Stage Tube Crunch", "Tube", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Tube }, { "tube_model", 2 }, { "col_drive", 14 },
            { "tube_bias", 20 }, { "tube_sag", 50 }, { "highcut", 12000 }, { "autogain", 1 } } },
        { "Cold Biased Sputter", "Tube", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Tube }, { "tube_model", 0 }, { "col_drive", 16 },
            { "tube_bias", -90 }, { "tube_sag", 70 }, { "col_mix", 70 }, { "autogain", 1 } } },
        { "Triode + Pentode Bus", "Tube", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Tube }, { "tube_model", 3 }, { "col_drive", 7 },
            { "col_mix", 70 }, { "autogain", 1 } } },
        { "Console N Channel", "Console", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Console }, { "con_model", 0 }, { "col_drive", 8 },
            { "con_crosstalk", 25 }, { "con_variance", 40 }, { "autogain", 1 } } },
        { "Console E Mix Bus", "Console", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Console }, { "con_model", 1 }, { "col_drive", 5 },
            { "con_crosstalk", 15 }, { "con_variance", 30 }, { "autogain", 1 } } },
        { "American A Punch", "Console", { { "b1_style", S_Transistor }, { "b1_drive", 6 }, { "col_type", CT_Console }, { "con_model", 2 }, { "col_drive", 10 },
            { "thump", 20 }, { "lowcut", 30 }, { "autogain", 1 } } },
        { "Tube Desk Warmth", "Console", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Console }, { "con_model", 3 }, { "col_drive", 6 },
            { "con_variance", 50 }, { "autogain", 1 } } },
        { "Inflate Master", "Loudness", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Inflator }, { "inf_effect", 60 }, { "inf_curve", 0 },
            { "inf_clip", 1 }, { "quality", 3 } } },
        { "Inflate Band Split", "Loudness", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Inflator }, { "inf_effect", 80 }, { "inf_curve", 20 },
            { "inf_split", 1 }, { "col_drive", 2 }, { "quality", 3 } } },
        { "Tape Then Inflate", "Loudness", { { "b1_style", S_TapeDeck }, { "b1_drive", 8 }, { "col_type", CT_Inflator }, { "inf_effect", 50 }, { "inf_curve", -10 },
            { "autogain", 0 }, { "quality", 3 } } },
        { "Crushed Drum Bus", "Destroy", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Destroy }, { "dst_crush", 75 }, { "dst_dark", 40 },
            { "col_mix", 60 }, { "col_drive", 6 }, { "thump", 20 } } },
        { "8-bit Crusher", "Destroy", { { "b1_style", S_Smooth }, { "b1_drive", 0 }, { "col_type", CT_Destroy }, { "dst_crush", 10 }, { "dst_bits", 6 },
            { "dst_rate", 8000 } } },
        { "Dying Battery", "Destroy", { { "b1_style", S_Germanium }, { "b1_drive", 18 }, { "col_type", CT_Destroy }, { "dst_starve", 70 }, { "dst_crush", 40 },
            { "dst_dark", 30 }, { "autogain", 1 } } },
        { "Telephone Wreck", "Destroy", { { "b1_style", S_Destroy }, { "b1_drive", 12 }, { "col_type", CT_Destroy }, { "dst_rate", 4000 }, { "dst_bits", 8 },
            { "dst_crush", 50 }, { "lowcut", 300 }, { "highcut", 3400 }, { "autogain", 1 } } },
        { "Germanium Fuzz Lead", "Fuzz", { { "b1_style", S_Germanium }, { "b1_drive", 24 }, { "lowcut", 60 }, { "highcut", 9000 }, { "autogain", 1 } } },
        { "Muff Wall", "Fuzz", { { "b1_style", S_Muff }, { "b1_drive", 22 }, { "lowcut", 60 }, { "highcut", 9000 }, { "autogain", 1 } } },
        { "Octave Up Fuzz", "Fuzz", { { "b1_style", S_OctaveFuzz }, { "b1_drive", 18 }, { "lowcut", 100 }, { "autogain", 1 } } },
        { "Analog Multiband (3 band)", "Multiband", { { "bands", 2 }, { "x1", 200 }, { "x2", 3000 },
            { "b1_style", S_TapeDeck }, { "b1_drive", 8 }, { "b2_style", S_Preamp }, { "b2_drive", 8 }, { "b3_style", S_Inflate }, { "b3_drive", 6 },
            { "col_type", CT_Console }, { "con_model", 0 }, { "col_drive", 3 }, { "autogain", 1 } } },
        { "Wreck Multiband (3 band)", "Multiband", { { "bands", 2 }, { "x1", 150 }, { "x2", 2500 },
            { "b1_style", S_Muff }, { "b1_drive", 14 }, { "b2_style", S_Destroy }, { "b2_drive", 16 }, { "b2_mix", 70 }, { "b3_style", S_OctaveFuzz }, { "b3_drive", 12 },
            { "col_type", CT_Destroy }, { "dst_dark", 25 }, { "dst_crush", 30 }, { "autogain", 1 } } },
        { "Moving Heat (3 band)", "Multiband", { { "bands", 2 }, { "x1", 250 }, { "x2", 4000 },
            { "b1_style", S_Preamp }, { "b1_drive", 10 }, { "b2_style", S_Germanium }, { "b2_drive", 12 }, { "b2_lfo", 50 }, { "b2_mix", 60 },
            { "b3_style", S_TapeDeck }, { "b3_drive", 8 }, { "lfosync", 4 }, { "lfoshape", 1 },
            { "col_type", CT_Tape }, { "tape_machine", 1 }, { "tape_wow", 20 }, { "col_drive", 3 }, { "autogain", 1 } } },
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
