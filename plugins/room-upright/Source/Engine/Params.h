// Parameter table shared by the processor, presets and tests. Pure C++.
#pragma once
#include <string>
#include <vector>

namespace ru
{
enum Model
{
    M_Upright, M_Felt, M_Tine, M_Reed, M_Clavi, M_Samples,
    kNumModels
};

enum Param
{
    P_MODEL, P_FELT, P_HAMMER, P_DYNAMICS, P_VELCURVE, P_DECAY, P_RELEASE,
    P_MECHANICS, P_PEDALNOISE, P_RESONANCE, P_TUNE, P_STRETCH, P_DETUNE,
    P_MIC, P_ROOMSIZE, P_WIDTH, P_TONE, P_DRIVE, P_TREMRATE, P_TREMDEPTH, P_TREMMODE,
    P_PHASER, P_LEVEL, P_POLY,
    kNumParams
};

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

inline const std::vector<std::string>& modelNames()
{
    static const std::vector<std::string> n { "Upright", "Felt Upright", "Tine Electric", "Reed Electric", "Clavi", "User Samples" };
    return n;
}

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> d = {
        { "model", "Instrument", ParamKind::Choice, 0, (float) (kNumModels - 1), 0, 0, "", modelNames() },
        { "felt", "Felt", ParamKind::Float, 0, 100, 0, 0, "%", {} },
        { "hammer", "Hammer", ParamKind::Float, 0, 100, 50, 0, "%", {} },
        { "dynamics", "Dynamics", ParamKind::Float, 0, 100, 60, 0, "%", {} },
        { "velcurve", "Velocity Curve", ParamKind::Float, -100, 100, 0, 0, "", {} },
        { "decay", "Sustain Length", ParamKind::Float, 25, 200, 100, 0, "%", {} },
        { "release", "Release", ParamKind::Float, 20, 2000, 250, 300, "ms", {} },
        { "mechanics", "Mechanics", ParamKind::Float, 0, 100, 35, 0, "%", {} },
        { "pedalnoise", "Pedal Noise", ParamKind::Float, 0, 100, 30, 0, "%", {} },
        { "resonance", "Resonance", ParamKind::Float, 0, 100, 30, 0, "%", {} },
        { "tune", "Tune", ParamKind::Float, -50, 50, 0, 0, "ct", {} },
        { "stretch", "Stretch Tuning", ParamKind::Float, 0, 100, 50, 0, "%", {} },
        { "detune", "Unison Detune", ParamKind::Float, 0, 100, 25, 0, "%", {} },
        { "mic", "Mic Blend", ParamKind::Float, 0, 100, 30, 0, "%", {} },
        { "roomsize", "Room Size", ParamKind::Float, 0, 100, 40, 0, "%", {} },
        { "width", "Width", ParamKind::Float, 0, 200, 100, 0, "%", {} },
        { "tone", "Tone", ParamKind::Float, -100, 100, 0, 0, "", {} },
        { "drive", "Drive", ParamKind::Float, 0, 100, 0, 0, "%", {} },
        { "tremrate", "Tremolo Rate", ParamKind::Float, 0.1f, 12, 4.5f, 3, "Hz", {} },
        { "tremdepth", "Tremolo Depth", ParamKind::Float, 0, 100, 0, 0, "%", {} },
        { "tremmode", "Tremolo Mode", ParamKind::Choice, 0, 1, 1, 0, "", { "Tremolo", "Autopan" } },
        { "phaser", "Phaser", ParamKind::Float, 0, 100, 0, 0, "%", {} },
        { "level", "Level", ParamKind::Float, -24, 12, 0, 0, "dB", {} },
        { "poly", "Polyphony", ParamKind::Choice, 0, 3, 1, 0, "", { "16", "32", "48", "64" } },
    };
    return d;
}

inline int paramIndex(const std::string& id)
{
    const auto& d = paramDefs();
    for (size_t i = 0; i < d.size(); ++i)
        if (d[i].id == id) return (int) i;
    return -1;
}

inline std::vector<float> defaultValues()
{
    std::vector<float> v;
    for (const auto& p : paramDefs()) v.push_back(p.def);
    return v;
}

inline int polyphonyFor(float choice) { const int c = (int) (choice + 0.5f); return c <= 0 ? 16 : c == 1 ? 32 : c == 2 ? 48 : 64; }
} // namespace ru
