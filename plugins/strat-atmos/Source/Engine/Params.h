// Parameter table shared by the processor, presets and tests. Pure C++.
#pragma once
#include <algorithm>
#include <string>
#include <vector>

namespace sa
{
enum AmpModel { A_Clean, A_Chime, A_Blues, A_Crunch, A_Lead, A_Heavy, A_Bass, kNumAmpModels,
                // 1.1 high-gain models, picked with the amp_hg parameter (amp_hg = 1 is A_USModern)
                A_USModern = kNumAmpModels, A_HotRod, A_German, A_Djent, A_BritMod, kNumAllAmpModels };
constexpr int kNumHgModels = kNumAllAmpModels - kNumAmpModels; // not counting "Off"
enum FuzzModel { FZ_Muff, FZ_Face, FZ_Octave, kNumFuzzModels };
enum OdModel { OD_Screamer, OD_Klone, OD_Boost, kNumOdModels };
enum PedalChorusModel { PC_Chorus, PC_Vibrato, kNumPedalChorusModels };
enum BoardOrder { BO_FuzzOdChorus, BO_OdFuzzChorus, BO_ChorusFuzzOd, kNumBoardOrders };
enum PedalType { PD_Off, PD_Overdrive, PD_Distortion, PD_Fuzz, kNumPedalTypes };
enum CabType { C_Off, C_1x12Open, C_2x12Open, C_4x12Closed, C_1x10Small, C_2x12Alnico, C_4x10Bass, C_User, kNumCabTypes };

enum ParamId
{
    P_INPUT, P_GATE_ON, P_GATE_THRESH,
    P_PEDAL_TYPE, P_PEDAL_DRIVE, P_PEDAL_TONE, P_PEDAL_LEVEL,
    P_AMP_MODEL, P_AMP_GAIN, P_AMP_BASS, P_AMP_MID, P_AMP_TREBLE, P_AMP_PRESENCE, P_AMP_MASTER, P_AMP_SAG, P_AMP_BRIGHT,
    P_CAB_TYPE, P_CAB_MIC, P_CAB_DISTANCE, P_CAB_LOWCUT, P_CAB_HIGHCUT,
    P_TREM_ON, P_TREM_RATE, P_TREM_DEPTH,
    P_CHORUS_ON, P_CHORUS_RATE, P_CHORUS_DEPTH, P_CHORUS_MIX,
    P_DELAY_ON, P_DELAY_TIME, P_DELAY_SYNC, P_DELAY_FEEDBACK, P_DELAY_TONE, P_DELAY_MOD, P_DELAY_PINGPONG, P_DELAY_MIX,
    P_REVERB_ON, P_REVERB_DECAY, P_REVERB_SIZE, P_REVERB_PREDELAY, P_REVERB_TONE, P_REVERB_MIX,
    P_OUTPUT, P_TUNER_MUTE,
    // ---- 1.1 (appended so 1.0 sessions and automation load unchanged)
    P_AMP_HG, P_AMP_DEPTH, P_AMP_TIGHT,
    P_FUZZ_ON, P_FUZZ_MODEL, P_FUZZ_SUSTAIN, P_FUZZ_TONE, P_FUZZ_VOLUME,
    P_OD_ON, P_OD_MODEL, P_OD_DRIVE, P_OD_TONE, P_OD_LEVEL,
    P_PCHO_ON, P_PCHO_MODEL, P_PCHO_RATE, P_PCHO_DEPTH, P_PCHO_TONE,
    P_BOARD_ORDER,
    P_WALL_ON, P_WALL_MIX, P_WALL_DECAY, P_WALL_TONE, P_WALL_DETUNE, P_WALL_GLIDE, P_WALL_REVERSE, P_WALL_SHIMMER, P_WALL_SWELL,
    kNumParams
};

enum class ParamKind { Float, Choice, Bool };

struct ParamDef
{
    std::string id, name;
    ParamKind kind;
    float min, max, def;
    float skewCentre; // 0 = linear; otherwise the value at the middle of the range
    std::string unit;
    std::vector<std::string> choices;
};

inline const std::vector<std::string>& ampModelNames()
{
    static const std::vector<std::string> n { "Clean", "Chime", "Blues", "Crunch", "Lead", "Heavy", "Bass" };
    return n;
}
// amp_hg choices: Off keeps the classic model from amp_model
inline const std::vector<std::string>& hgModelNames()
{
    static const std::vector<std::string> n { "Off", "US Modern", "Hot Rod", "German", "Djent", "Brit Mod" };
    return n;
}
// every amp model, classic then high gain, indexed like AmpModel
inline const std::vector<std::string>& allAmpModelNames()
{
    static const std::vector<std::string> n = []
    {
        auto v = ampModelNames();
        for (size_t i = 1; i < hgModelNames().size(); ++i) v.push_back(hgModelNames()[i]);
        return v;
    }();
    return n;
}
// the model the engine runs, from the amp_model and amp_hg values
inline int effectiveAmpModel(int ampModel, int hg)
{
    if (hg > 0 && hg <= kNumHgModels) return kNumAmpModels + hg - 1;
    return std::min(std::max(ampModel, 0), kNumAmpModels - 1);
}
inline const std::vector<std::string>& fuzzModelNames()
{
    static const std::vector<std::string> n { "Muff", "Face", "Octave" };
    return n;
}
inline const std::vector<std::string>& odModelNames()
{
    static const std::vector<std::string> n { "Screamer", "Klone", "Tight Boost" };
    return n;
}
inline const std::vector<std::string>& pedalChorusNames()
{
    static const std::vector<std::string> n { "Chorus", "Vibrato" };
    return n;
}
inline const std::vector<std::string>& boardOrderNames()
{
    static const std::vector<std::string> n { "Fuzz > OD > Chorus", "OD > Fuzz > Chorus", "Chorus > Fuzz > OD" };
    return n;
}
inline const std::vector<std::string>& pedalNames()
{
    static const std::vector<std::string> n { "Off", "Overdrive", "Distortion", "Fuzz" };
    return n;
}
inline const std::vector<std::string>& cabNames()
{
    static const std::vector<std::string> n { "Off (DI)", "1x12 Open Back", "2x12 Open Back", "4x12 Closed Back", "1x10 Small Combo", "2x12 Alnico", "4x10 Bass", "User IR" };
    return n;
}
inline const std::vector<std::string>& delaySyncNames()
{
    static const std::vector<std::string> n { "Free", "1/2", "1/4", "1/4D", "1/4T", "1/8", "1/8D", "1/8T", "1/16" };
    return n;
}
// delay length in quarter-note beats, by sync choice (0 = free, use milliseconds)
inline double delaySyncBeats(int i)
{
    static const double b[] = { 0, 2.0, 1.0, 1.5, 2.0 / 3.0, 0.5, 0.75, 1.0 / 3.0, 0.25 };
    return b[i < 0 || i > 8 ? 0 : i];
}

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> defs = []
    {
        std::vector<ParamDef> d;
        d.resize(kNumParams);
        auto F = [&](int i, const char* id, const char* name, float mn, float mx, float def, float skew, const char* unit)
        { d[(size_t) i] = { id, name, ParamKind::Float, mn, mx, def, skew, unit, {} }; };
        auto C = [&](int i, const char* id, const char* name, const std::vector<std::string>& c, float def)
        { d[(size_t) i] = { id, name, ParamKind::Choice, 0, (float) (c.size() - 1), def, 0, "", c }; };
        auto B = [&](int i, const char* id, const char* name, bool def)
        { d[(size_t) i] = { id, name, ParamKind::Bool, 0, 1, def ? 1.0f : 0.0f, 0, "", {} }; };

        F(P_INPUT, "input", "Input", -24, 24, 0, 0, "dB");
        B(P_GATE_ON, "gate_on", "Gate", false);
        F(P_GATE_THRESH, "gate_thresh", "Gate Threshold", -90, -20, -65, 0, "dB");

        C(P_PEDAL_TYPE, "pedal_type", "Pedal", pedalNames(), PD_Off);
        F(P_PEDAL_DRIVE, "pedal_drive", "Pedal Drive", 0, 10, 5, 0, "");
        F(P_PEDAL_TONE, "pedal_tone", "Pedal Tone", 0, 10, 5, 0, "");
        F(P_PEDAL_LEVEL, "pedal_level", "Pedal Level", -12, 12, 0, 0, "dB");

        C(P_AMP_MODEL, "amp_model", "Amp Model", ampModelNames(), A_Clean);
        F(P_AMP_GAIN, "amp_gain", "Gain", 0, 10, 4, 0, "");
        F(P_AMP_BASS, "amp_bass", "Bass", 0, 10, 5, 0, "");
        F(P_AMP_MID, "amp_mid", "Middle", 0, 10, 5, 0, "");
        F(P_AMP_TREBLE, "amp_treble", "Treble", 0, 10, 5, 0, "");
        F(P_AMP_PRESENCE, "amp_presence", "Presence", 0, 10, 5, 0, "");
        F(P_AMP_MASTER, "amp_master", "Master", 0, 10, 5, 0, "");
        F(P_AMP_SAG, "amp_sag", "Sag", 0, 100, 30, 0, "%");
        B(P_AMP_BRIGHT, "amp_bright", "Bright", false);

        C(P_CAB_TYPE, "cab_type", "Cabinet", cabNames(), C_1x12Open);
        F(P_CAB_MIC, "cab_mic", "Mic Position", 0, 100, 25, 0, "%");
        F(P_CAB_DISTANCE, "cab_distance", "Mic Distance", 0, 100, 15, 0, "%");
        F(P_CAB_LOWCUT, "cab_lowcut", "Low Cut", 20, 400, 60, 100, "Hz");
        F(P_CAB_HIGHCUT, "cab_highcut", "High Cut", 2000, 20000, 12000, 7000, "Hz");

        B(P_TREM_ON, "trem_on", "Tremolo", false);
        F(P_TREM_RATE, "trem_rate", "Tremolo Rate", 0.5f, 12, 4.5f, 3, "Hz");
        F(P_TREM_DEPTH, "trem_depth", "Tremolo Depth", 0, 100, 50, 0, "%");

        B(P_CHORUS_ON, "chorus_on", "Chorus", false);
        F(P_CHORUS_RATE, "chorus_rate", "Chorus Rate", 0.05f, 5, 0.6f, 0.8f, "Hz");
        F(P_CHORUS_DEPTH, "chorus_depth", "Chorus Depth", 0, 100, 45, 0, "%");
        F(P_CHORUS_MIX, "chorus_mix", "Chorus Mix", 0, 100, 50, 0, "%");

        B(P_DELAY_ON, "delay_on", "Delay", false);
        F(P_DELAY_TIME, "delay_time", "Delay Time", 20, 2000, 380, 400, "ms");
        C(P_DELAY_SYNC, "delay_sync", "Delay Sync", delaySyncNames(), 0);
        F(P_DELAY_FEEDBACK, "delay_feedback", "Delay Feedback", 0, 95, 35, 0, "%");
        F(P_DELAY_TONE, "delay_tone", "Delay Tone", 0, 100, 55, 0, "%");
        F(P_DELAY_MOD, "delay_mod", "Delay Modulation", 0, 100, 20, 0, "%");
        B(P_DELAY_PINGPONG, "delay_pingpong", "Ping-Pong", false);
        F(P_DELAY_MIX, "delay_mix", "Delay Mix", 0, 100, 25, 0, "%");

        B(P_REVERB_ON, "reverb_on", "Reverb", true);
        F(P_REVERB_DECAY, "reverb_decay", "Reverb Decay", 0.3f, 20, 2.2f, 3, "s");
        F(P_REVERB_SIZE, "reverb_size", "Reverb Size", 0, 100, 55, 0, "%");
        F(P_REVERB_PREDELAY, "reverb_predelay", "Reverb Pre-delay", 0, 200, 20, 0, "ms");
        F(P_REVERB_TONE, "reverb_tone", "Reverb Tone", 0, 100, 50, 0, "%");
        F(P_REVERB_MIX, "reverb_mix", "Reverb Mix", 0, 100, 18, 0, "%");

        F(P_OUTPUT, "output", "Output", -24, 12, 0, 0, "dB");
        B(P_TUNER_MUTE, "tuner_mute", "Tuner Mute", false);

        // ---- 1.1: high-gain amps
        C(P_AMP_HG, "amp_hg", "High-Gain Model", hgModelNames(), 0);
        F(P_AMP_DEPTH, "amp_depth", "Depth", 0, 10, 5, 0, "");
        F(P_AMP_TIGHT, "amp_tight", "Tight", 0, 100, 0, 0, "%");

        // ---- 1.1: pedalboard
        B(P_FUZZ_ON, "fuzz_on", "Fuzz", false);
        C(P_FUZZ_MODEL, "fuzz_model", "Fuzz Model", fuzzModelNames(), FZ_Muff);
        F(P_FUZZ_SUSTAIN, "fuzz_sustain", "Fuzz Sustain", 0, 10, 6, 0, "");
        F(P_FUZZ_TONE, "fuzz_tone", "Fuzz Tone", 0, 10, 5, 0, "");
        F(P_FUZZ_VOLUME, "fuzz_volume", "Fuzz Volume", -12, 12, 0, 0, "dB");
        B(P_OD_ON, "od_on", "Overdrive", false);
        C(P_OD_MODEL, "od_model", "Overdrive Model", odModelNames(), OD_Screamer);
        F(P_OD_DRIVE, "od_drive", "OD Drive", 0, 10, 4, 0, "");
        F(P_OD_TONE, "od_tone", "OD Tone", 0, 10, 5, 0, "");
        F(P_OD_LEVEL, "od_level", "OD Level", -12, 12, 0, 0, "dB");
        B(P_PCHO_ON, "pcho_on", "Chorus Pedal", false);
        C(P_PCHO_MODEL, "pcho_model", "Chorus Pedal Mode", pedalChorusNames(), PC_Chorus);
        F(P_PCHO_RATE, "pcho_rate", "Chorus Pedal Rate", 0.1f, 8, 0.8f, 1.2f, "Hz");
        F(P_PCHO_DEPTH, "pcho_depth", "Chorus Pedal Depth", 0, 100, 50, 0, "%");
        F(P_PCHO_TONE, "pcho_tone", "Chorus Pedal Tone", 0, 100, 50, 0, "%");
        C(P_BOARD_ORDER, "board_order", "Pedal Order", boardOrderNames(), BO_FuzzOdChorus);

        // ---- 1.1: shoegaze wall
        B(P_WALL_ON, "wall_on", "Wall", false);
        F(P_WALL_MIX, "wall_mix", "Wall Mix", 0, 100, 50, 0, "%");
        F(P_WALL_DECAY, "wall_decay", "Wall Decay", 1, 30, 8, 6, "s");
        F(P_WALL_TONE, "wall_tone", "Wall Tone", 0, 100, 45, 0, "%");
        F(P_WALL_DETUNE, "wall_detune", "Wall Detune", 0, 100, 40, 0, "%");
        F(P_WALL_GLIDE, "wall_glide", "Wall Glide", 0, 100, 0, 0, "%");
        F(P_WALL_REVERSE, "wall_reverse", "Wall Reverse", 0, 100, 0, 0, "%");
        F(P_WALL_SHIMMER, "wall_shimmer", "Wall Shimmer", 0, 100, 0, 0, "%");
        F(P_WALL_SWELL, "wall_swell", "Wall Swell", 0, 100, 0, 0, "%");
        return d;
    }();
    return defs;
}

inline std::vector<float> defaultValues()
{
    std::vector<float> v;
    for (const auto& d : paramDefs()) v.push_back(d.def);
    return v;
}

inline int paramIndex(const std::string& id)
{
    const auto& d = paramDefs();
    for (size_t i = 0; i < d.size(); ++i)
        if (d[i].id == id) return (int) i;
    return -1;
}
} // namespace sa
