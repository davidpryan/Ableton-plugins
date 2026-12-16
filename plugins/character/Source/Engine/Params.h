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

constexpr int kNumParams = kNumGlobal + kMaxBands * kNumBandParams;
inline constexpr int bandParam(int band, int p) { return kNumGlobal + band * kNumBandParams + p; }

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
        "Transformer", "Diode", "Transistor", "Fuzz", "Rectify", "Foldback", "Crush", "Smooth" };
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
