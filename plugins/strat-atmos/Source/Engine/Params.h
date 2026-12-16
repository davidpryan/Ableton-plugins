// Parameter table shared by the processor, presets and tests. Pure C++.
#pragma once
#include <string>
#include <vector>

namespace sa
{
enum AmpModel { A_Clean, A_Chime, A_Blues, A_Crunch, A_Lead, A_Heavy, A_Bass, kNumAmpModels };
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
