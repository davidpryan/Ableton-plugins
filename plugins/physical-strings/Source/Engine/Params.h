// Parameter table shared by the processor, presets and tests. Pure C++.
#pragma once
#include <string>
#include <vector>

namespace ps
{
enum Model
{
    M_MusicBox, M_Kalimba, M_Harp, M_Marimba, M_Tanpura,
    kNumModels
};

enum Param
{
    P_MODEL, P_HARDNESS, P_POSITION, P_NOISE, P_VELSENS, P_RELEASE, P_POLY,
    P_DECAY, P_DAMPING, P_CHARACTER, P_BODY, P_TUNE, P_DRIFT,
    P_DRONE, P_DRONERATE, P_DRONETUNING,
    P_REVERB, P_ROOMSIZE, P_WIDTH, P_SPREAD, P_TONE, P_LEVEL,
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

// Release at the top of its range means "ring": key up does not damp the note.
constexpr float kReleaseRingMs = 10000.0f;

inline const std::vector<std::string>& modelNames()
{
    static const std::vector<std::string> n { "Music Box", "Kalimba", "Harp", "Marimba", "Tanpura" };
    return n;
}

inline const std::vector<std::string>& droneTuningNames()
{
    static const std::vector<std::string> n { "Pa", "Ma", "Ni", "Sa" };
    return n;
}

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> d = {
        { "model", "Instrument", ParamKind::Choice, 0, (float) (kNumModels - 1), 0, 0, "", modelNames() },
        { "hardness", "Hardness", ParamKind::Float, 0, 100, 50, 0, "%", {} },
        { "position", "Position", ParamKind::Float, 0, 100, 25, 0, "%", {} },
        { "noise", "Contact Noise", ParamKind::Float, 0, 100, 30, 0, "%", {} },
        { "velsens", "Velocity", ParamKind::Float, 0, 100, 70, 0, "%", {} },
        { "release", "Release", ParamKind::Float, 20, kReleaseRingMs, kReleaseRingMs, 800, "ms", {} },
        { "poly", "Polyphony", ParamKind::Choice, 0, 3, 2, 0, "", { "8", "16", "32", "48" } },
        { "decay", "Decay", ParamKind::Float, 10, 400, 100, 100, "%", {} },
        { "damping", "Damping", ParamKind::Float, 0, 100, 40, 0, "%", {} },
        { "character", "Character", ParamKind::Float, 0, 100, 30, 0, "%", {} },
        { "body", "Body", ParamKind::Float, 0, 100, 50, 0, "%", {} },
        { "tune", "Tune", ParamKind::Float, -50, 50, 0, 0, "ct", {} },
        { "drift", "Drift", ParamKind::Float, 0, 100, 0, 0, "%", {} },
        { "drone", "Drone", ParamKind::Bool, 0, 1, 0, 0, "", {} },
        { "dronerate", "Drone Cycle", ParamKind::Float, 1.5f, 8, 3.5f, 3.5f, "s", {} },
        { "dronetuning", "Drone Tuning", ParamKind::Choice, 0, 3, 0, 0, "", droneTuningNames() },
        { "reverb", "Reverb", ParamKind::Float, 0, 100, 25, 0, "%", {} },
        { "roomsize", "Room Size", ParamKind::Float, 0, 100, 45, 0, "%", {} },
        { "width", "Width", ParamKind::Float, 0, 200, 100, 0, "%", {} },
        { "spread", "Spread", ParamKind::Float, 0, 100, 40, 0, "%", {} },
        { "tone", "Tone", ParamKind::Float, -100, 100, 0, 0, "", {} },
        { "level", "Level", ParamKind::Float, -24, 12, 0, 0, "dB", {} },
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

inline int polyphonyFor(float choice) { const int c = (int) (choice + 0.5f); return c <= 0 ? 8 : c == 1 ? 16 : c == 2 ? 32 : 48; }

// Semitone offset of the drone's first string from the root (Sa), per tuning choice.
// The other three strings are Sa, Sa and low Sa (-12).
inline int droneFirstString(int tuning)
{
    switch (tuning)
    {
        case 1: return -7;  // Ma, the fourth, below Sa
        case 2: return -1;  // Ni, the seventh, below Sa
        case 3: return 12;  // Sa an octave up
        default: return -5; // Pa, the fifth, below Sa
    }
}
} // namespace ps
