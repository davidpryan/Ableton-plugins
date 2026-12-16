#include "Presets.h"
#include <algorithm>

namespace sa
{
const std::vector<Preset>& factoryPresets()
{
    // Amp models, pedals and cabinets use the enums in Params.h.
    static const std::vector<Preset> p = {
        { "Init", "Basic", {} },

        // ---- ambient and dream-pop (the Oxis sound)
        { "Glass Cathedral", "Ambient", { { "output", -4 }, { "amp_model", A_Clean }, { "amp_gain", 3.5f }, { "amp_treble", 6.5f }, { "amp_bright", 1 },
            { "cab_type", C_2x12Alnico }, { "chorus_on", 1 }, { "chorus_rate", 0.35f }, { "chorus_depth", 55 }, { "chorus_mix", 45 },
            { "delay_on", 1 }, { "delay_sync", 6 }, { "delay_feedback", 48 }, { "delay_mix", 30 }, { "delay_mod", 35 }, { "delay_pingpong", 1 },
            { "reverb_on", 1 }, { "reverb_decay", 7.5f }, { "reverb_size", 85 }, { "reverb_mix", 38 }, { "reverb_predelay", 45 } } },
        { "Oxis Haze", "Ambient", { { "amp_model", A_Chime }, { "amp_gain", 3.0f }, { "amp_treble", 5.5f }, { "cab_type", C_1x12Open }, { "cab_mic", 45 },
            { "trem_on", 1 }, { "trem_rate", 3.2f }, { "trem_depth", 30 }, { "chorus_on", 1 }, { "chorus_rate", 0.25f }, { "chorus_depth", 70 }, { "chorus_mix", 50 },
            { "delay_on", 1 }, { "delay_sync", 3 }, { "delay_feedback", 55 }, { "delay_tone", 35 }, { "delay_mix", 28 }, { "delay_mod", 50 },
            { "reverb_on", 1 }, { "reverb_decay", 9.0f }, { "reverb_size", 90 }, { "reverb_tone", 35 }, { "reverb_mix", 42 } } },
        { "Underwater Arpeggio", "Ambient", { { "amp_model", A_Clean }, { "amp_gain", 4 }, { "amp_treble", 3.5f }, { "cab_type", C_2x12Open }, { "cab_mic", 70 },
            { "chorus_on", 1 }, { "chorus_rate", 0.18f }, { "chorus_depth", 90 }, { "chorus_mix", 60 }, { "cab_highcut", 6500 },
            { "delay_on", 1 }, { "delay_sync", 5 }, { "delay_feedback", 62 }, { "delay_tone", 25 }, { "delay_mix", 35 }, { "delay_mod", 70 },
            { "reverb_on", 1 }, { "reverb_decay", 6 }, { "reverb_size", 75 }, { "reverb_tone", 25 }, { "reverb_mix", 40 } } },
        { "Infinite Pad", "Ambient", { { "amp_model", A_Clean }, { "amp_gain", 3 }, { "amp_treble", 4 }, { "cab_type", C_2x12Alnico },
            { "delay_on", 1 }, { "delay_time", 820 }, { "delay_feedback", 80 }, { "delay_tone", 30 }, { "delay_mix", 40 }, { "delay_mod", 45 },
            { "reverb_on", 1 }, { "reverb_decay", 20 }, { "reverb_size", 100 }, { "reverb_tone", 40 }, { "reverb_mix", 60 }, { "reverb_predelay", 80 } } },
        { "Shoegaze Wall", "Ambient", { { "output", -8 }, { "pedal_type", PD_Fuzz }, { "pedal_drive", 7 }, { "pedal_tone", 4 }, { "amp_model", A_Chime }, { "amp_gain", 5 },
            { "cab_type", C_2x12Open }, { "chorus_on", 1 }, { "chorus_rate", 0.4f }, { "chorus_depth", 60 }, { "chorus_mix", 40 },
            { "delay_on", 1 }, { "delay_sync", 2 }, { "delay_feedback", 50 }, { "delay_mix", 30 }, { "delay_mod", 60 },
            { "reverb_on", 1 }, { "reverb_decay", 10 }, { "reverb_size", 95 }, { "reverb_mix", 50 }, { "gate_on", 1 }, { "gate_thresh", -60 } } },
        { "Slow Swell Tremolo", "Ambient", { { "amp_model", A_Blues }, { "amp_gain", 3 }, { "cab_type", C_1x12Open }, { "trem_on", 1 }, { "trem_rate", 1.2f },
            { "trem_depth", 70 }, { "reverb_on", 1 }, { "reverb_decay", 5 }, { "reverb_size", 70 }, { "reverb_mix", 35 } } },

        // ---- clean
        { "Sparkle Clean", "Clean", { { "output", -5 }, { "amp_model", A_Clean }, { "amp_gain", 4 }, { "amp_bass", 4.5f }, { "amp_mid", 4 }, { "amp_treble", 6.5f }, { "amp_bright", 1 },
            { "cab_type", C_1x12Open }, { "reverb_mix", 15 } } },
        { "Neck Pickup Jazz", "Clean", { { "amp_model", A_Clean }, { "amp_gain", 3.5f }, { "amp_bass", 6 }, { "amp_mid", 6 }, { "amp_treble", 3 },
            { "cab_type", C_2x12Open }, { "cab_mic", 60 }, { "reverb_mix", 12 }, { "reverb_decay", 1.4f } } },
        { "Funk Quack", "Clean", { { "output", -3 }, { "amp_model", A_Clean }, { "amp_gain", 4.5f }, { "amp_mid", 3 }, { "amp_treble", 7 }, { "amp_presence", 7 },
            { "cab_type", C_1x10Small }, { "cab_mic", 10 }, { "gate_on", 1 }, { "reverb_mix", 8 } } },
        { "Chorus Clean 80s", "Clean", { { "output", -1 }, { "amp_model", A_Clean }, { "amp_gain", 4 }, { "amp_treble", 6 }, { "cab_type", C_2x12Open },
            { "chorus_on", 1 }, { "chorus_rate", 0.8f }, { "chorus_depth", 50 }, { "chorus_mix", 55 }, { "delay_on", 1 }, { "delay_sync", 5 },
            { "delay_feedback", 25 }, { "delay_mix", 18 }, { "reverb_mix", 20 } } },
        { "Surf Spring-ish", "Clean", { { "output", -5 }, { "amp_model", A_Clean }, { "amp_gain", 5 }, { "amp_treble", 7 }, { "amp_bright", 1 }, { "cab_type", C_2x12Alnico },
            { "trem_on", 1 }, { "trem_rate", 6 }, { "trem_depth", 45 }, { "reverb_decay", 2.8f }, { "reverb_size", 35 }, { "reverb_tone", 75 }, { "reverb_mix", 40 } } },

        // ---- edge of break-up and crunch
        { "Edge of Breakup", "Crunch", { { "amp_model", A_Blues }, { "amp_gain", 5.5f }, { "amp_sag", 50 }, { "cab_type", C_1x12Open }, { "reverb_mix", 14 } } },
        { "Chime Strum", "Crunch", { { "amp_model", A_Chime }, { "amp_gain", 5 }, { "amp_treble", 6 }, { "cab_type", C_2x12Alnico }, { "reverb_mix", 16 } } },
        { "Plexi Crunch", "Crunch", { { "amp_model", A_Crunch }, { "amp_gain", 6 }, { "amp_mid", 6.5f }, { "cab_type", C_4x12Closed }, { "reverb_mix", 10 } } },
        { "Blues Lead", "Crunch", { { "output", -4 }, { "pedal_type", PD_Overdrive }, { "pedal_drive", 4 }, { "pedal_tone", 5.5f }, { "pedal_level", 3 },
            { "amp_model", A_Blues }, { "amp_gain", 5 }, { "cab_type", C_1x12Open }, { "delay_on", 1 }, { "delay_time", 420 }, { "delay_feedback", 25 },
            { "delay_mix", 18 }, { "reverb_mix", 15 } } },
        { "Indie Jangle", "Crunch", { { "amp_model", A_Chime }, { "amp_gain", 4 }, { "amp_bass", 4 }, { "amp_treble", 6.5f }, { "cab_type", C_1x12Open },
            { "cab_mic", 15 }, { "chorus_on", 1 }, { "chorus_mix", 25 }, { "reverb_mix", 22 } } },

        // ---- high gain and lead
        { "Singing Lead", "Lead", { { "amp_model", A_Lead }, { "amp_gain", 6 }, { "amp_mid", 6.5f }, { "cab_type", C_4x12Closed }, { "cab_mic", 35 },
            { "gate_on", 1 }, { "delay_on", 1 }, { "delay_time", 480 }, { "delay_feedback", 35 }, { "delay_mix", 22 }, { "reverb_mix", 20 } } },
        { "Heavy Rhythm", "Lead", { { "amp_model", A_Heavy }, { "amp_gain", 6.5f }, { "amp_mid", 4 }, { "amp_bass", 6 }, { "cab_type", C_4x12Closed },
            { "gate_on", 1 }, { "gate_thresh", -55 }, { "reverb_on", 0 } } },
        { "Fuzz Riff", "Lead", { { "output", -4 }, { "pedal_type", PD_Fuzz }, { "pedal_drive", 8 }, { "pedal_tone", 6 }, { "amp_model", A_Crunch }, { "amp_gain", 3.5f },
            { "cab_type", C_4x12Closed }, { "reverb_mix", 10 } } },
        { "Rat Grind", "Lead", { { "output", -9 }, { "pedal_type", PD_Distortion }, { "pedal_drive", 6 }, { "pedal_tone", 5 }, { "amp_model", A_Clean }, { "amp_gain", 4.5f },
            { "cab_type", C_2x12Open }, { "gate_on", 1 }, { "reverb_mix", 12 } } },

        // ---- other sources
        { "Bass DI Warmth", "Bass", { { "amp_model", A_Bass }, { "amp_gain", 4.5f }, { "amp_bass", 6 }, { "cab_type", C_4x10Bass }, { "cab_lowcut", 30 },
            { "reverb_on", 0 } } },
        { "Grimes Synth Grit", "Synth", { { "output", -4 }, { "pedal_type", PD_Distortion }, { "pedal_drive", 4 }, { "amp_model", A_Crunch }, { "amp_gain", 4 },
            { "cab_type", C_1x10Small }, { "cab_highcut", 9000 }, { "chorus_on", 1 }, { "chorus_mix", 35 }, { "delay_on", 1 }, { "delay_sync", 5 },
            { "delay_pingpong", 1 }, { "delay_mix", 20 }, { "reverb_mix", 20 } } },
        { "Lo-fi Vocal Amp", "Vocal", { { "amp_model", A_Chime }, { "amp_gain", 3 }, { "cab_type", C_1x10Small }, { "cab_mic", 80 }, { "cab_lowcut", 180 },
            { "cab_highcut", 5000 }, { "reverb_mix", 25 } } },
        { "Tuner (muted)", "Utility", { { "tuner_mute", 1 }, { "reverb_on", 0 } } },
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
} // namespace sa
