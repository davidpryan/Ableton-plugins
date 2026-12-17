// Parameter table shared by the processor, presets and tests. Pure C++.
#pragma once
#include <string>
#include <vector>

namespace ch
{
constexpr int kMaxBands = 4;

enum Style
{
    S_Tape, S_HotTape, S_TubeClean, S_TubeWarm, S_Triode, S_Pentode, S_ConsoleN, S_ConsoleE,
    S_Transformer, S_Diode, S_Transistor, S_Fuzz, S_Rectify, S_Foldback, S_Crush, S_Smooth,
    // wave 2 (appended so saved sets keep their style numbers)
    S_TapeDeck, S_Preamp, S_Inflate, S_Germanium, S_Muff, S_OctaveFuzz, S_Destroy,
    kNumStyles
};

// global parameters
enum GlobalParam
{
    G_BANDS, G_X1, G_X2, G_X3, G_INPUT, G_OUTPUT, G_MIX, G_PUNISH, G_AUTOGAIN,
    G_LOWCUT, G_THUMP, G_HIGHCUT, G_QUALITY, G_LFO_RATE, G_LFO_SYNC, G_LFO_SHAPE,
    kNumGlobal
};

// per-band parameters
enum BandParam
{
    B_STYLE, B_DRIVE, B_TONE, B_FEEDBACK, B_DYNAMICS, B_LFO, B_MIX, B_LEVEL, B_STEREO, B_MUTE, B_SOLO,
    kNumBandParams
};

// colour stage (wave 2): a tape, tube, console, inflator or destroy unit before or after the bands.
// Appended after the band parameters so the existing parameter order is unchanged.
enum ColourType { CT_Off, CT_Tape, CT_Tube, CT_Console, CT_Inflator, CT_Destroy, kNumColourTypes };
enum ColourParam
{
    M_TYPE, M_POS, M_DRIVE, M_MIX, M_TRIM,
    M_TAPE_MACHINE, M_TAPE_SPEED, M_TAPE_BIAS, M_TAPE_WOW, M_TAPE_FLUTTER, M_TAPE_NOISE,
    M_TUBE_MODEL, M_TUBE_BIAS, M_TUBE_SAG,
    M_CON_MODEL, M_CON_CROSSTALK, M_CON_VARIANCE, M_CON_NOISE,
    M_INF_EFFECT, M_INF_CURVE, M_INF_CLIP, M_INF_SPLIT,
    M_DST_CRUSH, M_DST_BITS, M_DST_RATE, M_DST_DARK, M_DST_STARVE,
    kNumColourParams
};

constexpr int kNumParams = kNumGlobal + kMaxBands * kNumBandParams + kNumColourParams;
inline constexpr int bandParam(int band, int p) { return kNumGlobal + band * kNumBandParams + p; }
inline constexpr int colourParam(int p) { return kNumGlobal + kMaxBands * kNumBandParams + p; }

enum class ParamKind { Float, Choice, Bool };

struct ParamDef
{
    std::string id, name;
    ParamKind kind;
    float min, max, def;
    float skewCentre; // 0 = linear; otherwise value at the middle of the range
    std::string unit;
    std::vector<std::string> choices;
};

inline const std::vector<std::string>& styleNames()
{
    static const std::vector<std::string> n {
        "Tape", "Hot Tape", "Tube Clean", "Tube Warm", "Triode", "Pentode", "Console N", "Console E",
        "Transformer", "Diode", "Transistor", "Fuzz", "Rectify", "Foldback", "Crush", "Smooth",
        "Tape Deck", "Preamp Tube", "Inflate", "Germanium Fuzz", "Muff Fuzz", "Octave Fuzz", "Destroy" };
    return n;
}

inline const std::vector<std::string>& colourTypeNames()
{
    static const std::vector<std::string> n { "Off", "Tape", "Tube", "Console", "Inflator", "Destroy" };
    return n;
}

inline const std::vector<std::string>& syncNames()
{
    static const std::vector<std::string> n { "Free", "4 bars", "2 bars", "1/1", "1/2", "1/4", "1/8", "1/16", "1/2T", "1/4T", "1/8T", "1/4D", "1/8D" };
    return n;
}
// length of one LFO cycle in quarter-note beats, indexed by sync choice (0 = free)
inline double syncBeats(int i)
{
    static const double b[] = { 0, 16, 8, 4, 2, 1, 0.5, 0.25, 4.0 / 3.0, 2.0 / 3.0, 1.0 / 3.0, 1.5, 0.75 };
    return b[i < 0 || i > 12 ? 0 : i];
}

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> defs = []
    {
        std::vector<ParamDef> d;
        d.push_back({ "bands", "Bands", ParamKind::Choice, 0, 3, 0, 0, "", { "1", "2", "3", "4" } });
        d.push_back({ "x1", "Crossover 1", ParamKind::Float, 40, 16000, 200, 1000, "Hz", {} });
        d.push_back({ "x2", "Crossover 2", ParamKind::Float, 40, 16000, 1500, 1000, "Hz", {} });
        d.push_back({ "x3", "Crossover 3", ParamKind::Float, 40, 16000, 6000, 1000, "Hz", {} });
        d.push_back({ "input", "Input", ParamKind::Float, -24, 24, 0, 0, "dB", {} });
        d.push_back({ "output", "Output", ParamKind::Float, -24, 24, 0, 0, "dB", {} });
        d.push_back({ "mix", "Mix", ParamKind::Float, 0, 100, 100, 0, "%", {} });
        d.push_back({ "punish", "Punish", ParamKind::Bool, 0, 1, 0, 0, "", {} });
        d.push_back({ "autogain", "Auto Gain", ParamKind::Bool, 0, 1, 0, 0, "", {} });
        d.push_back({ "lowcut", "Low Cut", ParamKind::Float, 10, 800, 10, 80, "Hz", {} });
        d.push_back({ "thump", "Thump", ParamKind::Float, 0, 100, 0, 0, "%", {} });
        d.push_back({ "highcut", "High Cut", ParamKind::Float, 1000, 22000, 22000, 6000, "Hz", {} });
        d.push_back({ "quality", "Oversampling", ParamKind::Choice, 0, 3, 2, 0, "", { "1x", "2x", "4x", "8x" } });
        d.push_back({ "lforate", "LFO Rate", ParamKind::Float, 0.05f, 20, 1, 1, "Hz", {} });
        d.push_back({ "lfosync", "LFO Sync", ParamKind::Choice, 0, 12, 0, 0, "", syncNames() });
        d.push_back({ "lfoshape", "LFO Shape", ParamKind::Choice, 0, 4, 0, 0, "", { "Sine", "Triangle", "Saw", "Square", "Random" } });
        for (int b = 0; b < kMaxBands; ++b)
        {
            const std::string p = "b" + std::to_string(b + 1) + "_";
            const std::string n = "Band " + std::to_string(b + 1) + " ";
            const float defStyle = (float) (b == 0 ? S_Tape : b == 1 ? S_TubeWarm : b == 2 ? S_ConsoleE : S_Smooth);
            d.push_back({ p + "style", n + "Style", ParamKind::Choice, 0, (float) (kNumStyles - 1), defStyle, 0, "", styleNames() });
            d.push_back({ p + "drive", n + "Drive", ParamKind::Float, 0, 36, 6, 0, "dB", {} });
            d.push_back({ p + "tone", n + "Tone", ParamKind::Float, -100, 100, 0, 0, "", {} });
            d.push_back({ p + "feedback", n + "Feedback", ParamKind::Float, 0, 100, 0, 0, "%", {} });
            d.push_back({ p + "dynamics", n + "Dynamics", ParamKind::Float, -100, 100, 0, 0, "%", {} });
            d.push_back({ p + "lfo", n + "LFO Depth", ParamKind::Float, -100, 100, 0, 0, "%", {} });
            d.push_back({ p + "mix", n + "Mix", ParamKind::Float, 0, 100, 100, 0, "%", {} });
            d.push_back({ p + "level", n + "Level", ParamKind::Float, -24, 24, 0, 0, "dB", {} });
            d.push_back({ p + "stereo", n + "Stereo", ParamKind::Choice, 0, 2, 0, 0, "", { "Stereo", "Mid", "Side" } });
            d.push_back({ p + "mute", n + "Mute", ParamKind::Bool, 0, 1, 0, 0, "", {} });
            d.push_back({ p + "solo", n + "Solo", ParamKind::Bool, 0, 1, 0, 0, "", {} });
        }
        // colour stage
        d.push_back({ "col_type", "Colour Type", ParamKind::Choice, 0, (float) (kNumColourTypes - 1), (float) CT_Off, 0, "", colourTypeNames() });
        d.push_back({ "col_pos", "Colour Position", ParamKind::Choice, 0, 1, 1, 0, "", { "Pre", "Post" } });
        d.push_back({ "col_drive", "Colour Drive", ParamKind::Float, -12, 24, 0, 0, "dB", {} });
        d.push_back({ "col_mix", "Colour Mix", ParamKind::Float, 0, 100, 100, 0, "%", {} });
        d.push_back({ "col_trim", "Colour Trim", ParamKind::Float, -18, 18, 0, 0, "dB", {} });
        d.push_back({ "tape_machine", "Tape Machine", ParamKind::Choice, 0, 3, 0, 0, "", { "Studio 2-Track", "British 4-Track", "Valve Master", "Cassette Deck" } });
        d.push_back({ "tape_speed", "Tape Speed", ParamKind::Choice, 0, 3, 2, 0, "", { "3.75 ips", "7.5 ips", "15 ips", "30 ips" } });
        d.push_back({ "tape_bias", "Tape Bias", ParamKind::Float, -100, 100, 0, 0, "", {} });
        d.push_back({ "tape_wow", "Tape Wow", ParamKind::Float, 0, 100, 0, 0, "%", {} });
        d.push_back({ "tape_flutter", "Tape Flutter", ParamKind::Float, 0, 100, 0, 0, "%", {} });
        d.push_back({ "tape_noise", "Tape Noise", ParamKind::Float, 0, 100, 0, 0, "%", {} });
        d.push_back({ "tube_model", "Tube Model", ParamKind::Choice, 0, 3, 0, 0, "", { "12AX7 Preamp", "12AT7 Line", "Two Stage", "Triode + Pentode" } });
        d.push_back({ "tube_bias", "Tube Bias", ParamKind::Float, -100, 100, 0, 0, "", {} });
        d.push_back({ "tube_sag", "Tube Sag", ParamKind::Float, 0, 100, 30, 0, "%", {} });
        d.push_back({ "con_model", "Console Model", ParamKind::Choice, 0, 3, 0, 0, "", { "British N", "British E", "American A", "Tube Desk" } });
        d.push_back({ "con_crosstalk", "Console Crosstalk", ParamKind::Float, 0, 100, 20, 0, "%", {} });
        d.push_back({ "con_variance", "Console Variance", ParamKind::Float, 0, 100, 30, 0, "%", {} });
        d.push_back({ "con_noise", "Console Noise", ParamKind::Float, 0, 100, 0, 0, "%", {} });
        d.push_back({ "inf_effect", "Inflator Effect", ParamKind::Float, 0, 100, 50, 0, "%", {} });
        d.push_back({ "inf_curve", "Inflator Curve", ParamKind::Float, -50, 50, 0, 0, "", {} });
        d.push_back({ "inf_clip", "Inflator Clip", ParamKind::Bool, 0, 1, 1, 0, "", {} });
        d.push_back({ "inf_split", "Inflator Band Split", ParamKind::Bool, 0, 1, 0, 0, "", {} });
        d.push_back({ "dst_crush", "Destroy Crush", ParamKind::Float, 0, 100, 30, 0, "%", {} });
        d.push_back({ "dst_bits", "Destroy Bits", ParamKind::Float, 1, 16, 16, 0, "bit", {} });
        d.push_back({ "dst_rate", "Destroy Rate", ParamKind::Float, 200, 48000, 48000, 6000, "Hz", {} });
        d.push_back({ "dst_dark", "Destroy Darkness", ParamKind::Float, 0, 100, 0, 0, "%", {} });
        d.push_back({ "dst_starve", "Destroy Starve", ParamKind::Float, 0, 100, 0, 0, "%", {} });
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
} // namespace ch
