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

        // ---- 1.1: high gain (appended so 1.0 program numbers stay put)
        { "Rectified Chug", "High Gain", { { "amp_hg", 1 }, { "amp_gain", 7 }, { "amp_bass", 6 }, { "amp_mid", 3.5f }, { "amp_treble", 6 }, { "amp_depth", 6 },
            { "cab_type", C_4x12Closed }, { "cab_mic", 30 }, { "gate_on", 1 }, { "gate_thresh", -58 }, { "reverb_on", 0 } } },
        { "Hot Rod Rhythm", "High Gain", { { "amp_hg", 2 }, { "amp_gain", 6 }, { "amp_mid", 5.5f }, { "amp_tight", 30 }, { "cab_type", C_4x12Closed },
            { "gate_on", 1 }, { "gate_thresh", -58 }, { "od_on", 1 }, { "od_model", OD_Boost }, { "od_drive", 4 }, { "od_tone", 5 }, { "reverb_mix", 8 } } },
        { "German Lead", "High Gain", { { "amp_hg", 3 }, { "amp_gain", 7.5f }, { "amp_mid", 6.5f }, { "cab_type", C_4x12Closed }, { "cab_mic", 40 }, { "gate_on", 1 },
            { "delay_on", 1 }, { "delay_sync", 6 }, { "delay_feedback", 35 }, { "delay_mix", 20 }, { "reverb_mix", 18 }, { "reverb_decay", 3 } } },
        { "Djent Tight", "High Gain", { { "amp_hg", 4 }, { "amp_gain", 6.5f }, { "amp_bass", 5.5f }, { "amp_mid", 6 }, { "amp_tight", 45 }, { "amp_depth", 4 },
            { "cab_type", C_4x12Closed }, { "cab_mic", 20 }, { "cab_lowcut", 80 }, { "gate_on", 1 }, { "gate_thresh", -52 },
            { "od_on", 1 }, { "od_model", OD_Screamer }, { "od_drive", 0 }, { "od_tone", 6 }, { "od_level", 6 }, { "reverb_on", 0 } } },
        { "Brit Mod Solo", "High Gain", { { "amp_hg", 5 }, { "amp_gain", 7 }, { "amp_mid", 7 }, { "amp_presence", 6 }, { "cab_type", C_4x12Closed },
            { "gate_on", 1 }, { "delay_on", 1 }, { "delay_time", 450 }, { "delay_feedback", 30 }, { "delay_mix", 22 }, { "reverb_mix", 15 } } },

        // ---- 1.1: pedalboard
        { "Muff Lead", "Pedalboard", { { "output", -3 }, { "fuzz_on", 1 }, { "fuzz_model", FZ_Muff }, { "fuzz_sustain", 7 }, { "fuzz_tone", 5.5f }, { "amp_model", A_Clean },
            { "amp_gain", 4 }, { "cab_type", C_2x12Open }, { "delay_on", 1 }, { "delay_time", 520 }, { "delay_feedback", 35 }, { "delay_mix", 22 }, { "reverb_mix", 20 } } },
        { "Klone Blues", "Pedalboard", { { "output", -2 }, { "od_on", 1 }, { "od_model", OD_Klone }, { "od_drive", 4 }, { "od_tone", 5.5f }, { "od_level", 3 },
            { "amp_model", A_Blues }, { "amp_gain", 4 }, { "cab_type", C_1x12Open }, { "reverb_mix", 16 } } },
        { "Screamer Into Plexi", "Pedalboard", { { "output", -3 }, { "od_on", 1 }, { "od_model", OD_Screamer }, { "od_drive", 3 }, { "od_tone", 6 }, { "od_level", 5 },
            { "amp_model", A_Crunch }, { "amp_gain", 6.5f }, { "cab_type", C_4x12Closed }, { "gate_on", 1 }, { "reverb_mix", 12 } } },
        { "Octave Fuzz Riff", "Pedalboard", { { "fuzz_on", 1 }, { "fuzz_model", FZ_Octave }, { "fuzz_sustain", 7 }, { "fuzz_tone", 6 },
            { "amp_model", A_Crunch }, { "amp_gain", 3.5f }, { "cab_type", C_4x12Closed }, { "reverb_mix", 10 } } },
        { "Germanium Face", "Pedalboard", { { "fuzz_on", 1 }, { "fuzz_model", FZ_Face }, { "fuzz_sustain", 7.5f }, { "fuzz_tone", 6 },
            { "amp_model", A_Blues }, { "amp_gain", 3.5f }, { "cab_type", C_2x12Alnico }, { "reverb_mix", 14 } } },
        { "Fuzz Stack", "Pedalboard", { { "od_on", 1 }, { "od_model", OD_Screamer }, { "od_drive", 5 }, { "fuzz_on", 1 }, { "fuzz_model", FZ_Muff },
            { "fuzz_sustain", 6 }, { "fuzz_tone", 4 }, { "board_order", BO_OdFuzzChorus }, { "amp_model", A_Chime }, { "amp_gain", 3.5f },
            { "cab_type", C_2x12Open }, { "reverb_mix", 15 } } },
        { "Watery Vibrato", "Pedalboard", { { "pcho_on", 1 }, { "pcho_model", PC_Vibrato }, { "pcho_rate", 5.5f }, { "pcho_depth", 45 }, { "pcho_tone", 40 },
            { "amp_model", A_Clean }, { "amp_gain", 4 }, { "amp_treble", 6 }, { "cab_type", C_2x12Open }, { "reverb_mix", 22 } } },
        { "Chorus Into Crunch", "Pedalboard", { { "pcho_on", 1 }, { "pcho_model", PC_Chorus }, { "pcho_rate", 0.7f }, { "pcho_depth", 60 }, { "pcho_tone", 35 },
            { "board_order", BO_ChorusFuzzOd }, { "od_on", 1 }, { "od_model", OD_Klone }, { "od_drive", 3 }, { "amp_model", A_Chime }, { "amp_gain", 5 },
            { "cab_type", C_2x12Alnico }, { "delay_on", 1 }, { "delay_sync", 5 }, { "delay_feedback", 30 }, { "delay_mix", 18 }, { "reverb_mix", 20 } } },

        // ---- 1.1: shoegaze wall
        { "Glide Wall", "Shoegaze", { { "output", -1 }, { "fuzz_on", 1 }, { "fuzz_model", FZ_Muff }, { "fuzz_sustain", 6 }, { "fuzz_tone", 4 },
            { "amp_model", A_Chime }, { "amp_gain", 4.5f }, { "cab_type", C_2x12Open }, { "wall_on", 1 }, { "wall_mix", 60 }, { "wall_decay", 9 },
            { "wall_glide", 70 }, { "wall_reverse", 60 }, { "wall_detune", 50 }, { "wall_tone", 40 }, { "reverb_mix", 25 }, { "reverb_decay", 5 } } },
        { "Reverse Bloom", "Shoegaze", { { "amp_model", A_Clean }, { "amp_gain", 4 }, { "cab_type", C_2x12Alnico }, { "pcho_on", 1 }, { "pcho_depth", 40 },
            { "wall_on", 1 }, { "wall_mix", 70 }, { "wall_decay", 12 }, { "wall_reverse", 100 }, { "wall_detune", 30 }, { "wall_tone", 50 }, { "reverb_mix", 20 } } },
        { "Shimmer Wall", "Shoegaze", { { "amp_model", A_Clean }, { "amp_gain", 3.5f }, { "amp_treble", 6 }, { "cab_type", C_2x12Alnico },
            { "wall_on", 1 }, { "wall_mix", 65 }, { "wall_decay", 16 }, { "wall_shimmer", 60 }, { "wall_detune", 35 }, { "wall_tone", 60 },
            { "delay_on", 1 }, { "delay_sync", 3 }, { "delay_feedback", 40 }, { "delay_mix", 20 }, { "reverb_mix", 25 } } },
        { "Bowed Swells", "Shoegaze", { { "output", 3 }, { "amp_model", A_Blues }, { "amp_gain", 3.5f }, { "cab_type", C_1x12Open }, { "wall_on", 1 }, { "wall_mix", 55 },
            { "wall_swell", 55 }, { "wall_decay", 10 }, { "wall_detune", 40 }, { "wall_shimmer", 25 }, { "reverb_mix", 30 }, { "reverb_decay", 6 } } },
        { "Fuzz Wall Max", "Shoegaze", { { "output", -1 }, { "fuzz_on", 1 }, { "fuzz_model", FZ_Muff }, { "fuzz_sustain", 9 }, { "fuzz_tone", 3.5f },
            { "od_on", 1 }, { "od_model", OD_Screamer }, { "od_drive", 6 }, { "board_order", BO_OdFuzzChorus }, { "amp_hg", 3 }, { "amp_gain", 4 },
            { "cab_type", C_4x12Closed }, { "gate_on", 1 }, { "gate_thresh", -60 }, { "wall_on", 1 }, { "wall_mix", 60 }, { "wall_decay", 14 },
            { "wall_detune", 70 }, { "wall_glide", 30 }, { "wall_reverse", 30 }, { "wall_tone", 35 }, { "reverb_mix", 30 }, { "reverb_decay", 8 } } },
        { "Dream Pop Haze", "Shoegaze", { { "amp_model", A_Chime }, { "amp_gain", 3.5f }, { "cab_type", C_1x12Open }, { "pcho_on", 1 }, { "pcho_model", PC_Vibrato },
            { "pcho_rate", 0.5f }, { "pcho_depth", 25 }, { "trem_on", 1 }, { "trem_rate", 2.5f }, { "trem_depth", 25 }, { "wall_on", 1 }, { "wall_mix", 50 },
            { "wall_decay", 7 }, { "wall_glide", 40 }, { "wall_detune", 60 }, { "wall_shimmer", 15 }, { "wall_reverse", 20 }, { "reverb_mix", 30 } } },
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
