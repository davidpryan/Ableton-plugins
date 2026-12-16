// Parameter table shared by the processor, presets and tests. Pure C++.
#pragma once
#include <string>
#include <vector>

namespace dsl
{
constexpr int kNumSlots = 8;

// Every slot can run any of these voice models.
enum Model
{
    M_KICK, M_KICK808, M_KICK909, M_SNARE808, M_SNARE909, M_CLAP, M_HAT, M_TOM,
    M_RIM, M_COWBELL, M_CLAVE, M_LOGDRUM,
    kNumModels
};

inline const std::vector<std::string>& modelNames()
{
    static const std::vector<std::string> n { "Kick Designer", "808 Kick", "909 Kick", "808 Snare", "909 Snare", "Clap",
                                              "Hi-Hat", "Tom", "Rim / Click", "Cowbell", "Clave", "Log Drum" };
    return n;
}

// Short names for pads.
inline const std::vector<std::string>& modelShortNames()
{
    static const std::vector<std::string> n { "KICK", "808", "909 KICK", "808 SN", "909 SN", "CLAP",
                                              "HAT", "TOM", "RIM", "COWBELL", "CLAVE", "LOG DRUM" };
    return n;
}

// Base pitch of each model at Tune 0, in Hz.
inline float modelBaseHz(int m)
{
    static const float f[kNumModels] = { 50.f, 49.f, 56.f, 180.f, 190.f, 1100.f, 1.0f, 110.f, 1700.f, 540.f, 2500.f, 98.f };
    return m >= 0 && m < kNumModels ? f[m] : 50.f;
}

enum SlotParam
{
    S_MODEL, S_NOTE, S_TUNE, S_DECAY, S_PUNCH, S_SWEEP, S_TONE, S_CLICK, S_NOISE, S_DRIVE,
    S_LEVEL, S_PAN, S_CHOKE,
    kNumSlotParams
};

enum GlobalParam
{
    G_VELSENS, G_GLIDE, G_CHROMATIC, G_DRIVE, G_COMP, G_OUTPUT,
    kNumGlobal
};

constexpr int kNumParams = kNumSlots * kNumSlotParams + kNumGlobal;
inline constexpr int slotParam(int slot, int p) { return slot * kNumSlotParams + p; }
inline constexpr int globalParam(int g) { return kNumSlots * kNumSlotParams + g; }

// Chromatic playing: notes from this one up play the chromatic slot, pitched relative to it.
constexpr int kChromaticBaseNote = 60;

enum class ParamKind { Float, Choice, Bool, Int };

struct ParamDef
{
    std::string id, name;
    ParamKind kind;
    float min, max, def;
    float skewCentre; // 0 = linear; otherwise the value at the middle of the range
    std::string unit;
    std::vector<std::string> choices;
};

inline const std::vector<std::string>& slotKnobNames()
{
    // Index by SlotParam
    static const std::vector<std::string> n { "Model", "Note", "Tune", "Decay", "Punch", "Sweep", "Tone", "Click",
                                              "Noise", "Drive", "Level", "Pan", "Choke" };
    return n;
}

// Default kit: kick, snare, clap, closed hat, open hat, tom, cowbell, log drum.
struct SlotDefault { int model; int note; float decay; float tone; float level; float pan; int choke; };
inline const SlotDefault& slotDefault(int s)
{
    static const SlotDefault d[kNumSlots] = {
        { M_KICK, 36, 450, 0, 0, 0, 0 },
        { M_SNARE909, 38, 220, 10, -2, 0, 0 },
        { M_CLAP, 39, 260, 0, -3, 6, 0 },
        { M_HAT, 42, 60, 20, -8, -15, 1 },
        { M_HAT, 46, 420, 20, -9, -15, 1 },
        { M_TOM, 45, 380, 0, -4, 20, 0 },
        { M_COWBELL, 56, 220, 0, -10, 25, 0 },
        { M_LOGDRUM, 47, 500, 0, -3, 0, 0 },
    };
    return d[s < 0 ? 0 : (s >= kNumSlots ? kNumSlots - 1 : s)];
}

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> defs = []
    {
        std::vector<ParamDef> d;
        for (int s = 0; s < kNumSlots; ++s)
        {
            const auto& sd = slotDefault(s);
            const std::string p = "s" + std::to_string(s + 1) + "_";
            const std::string n = "Slot " + std::to_string(s + 1) + " ";
            d.push_back({ p + "model", n + "Model", ParamKind::Choice, 0, (float) kNumModels - 1, (float) sd.model, 0, "", modelNames() });
            d.push_back({ p + "note", n + "Note", ParamKind::Int, 0, 127, (float) sd.note, 0, "", {} });
            d.push_back({ p + "tune", n + "Tune", ParamKind::Float, -24, 24, 0, 0, "st", {} });
            d.push_back({ p + "decay", n + "Decay", ParamKind::Float, 10, 4000, sd.decay, 300, "ms", {} });
            d.push_back({ p + "punch", n + "Punch", ParamKind::Float, 0, 100, 50, 0, "%", {} });
            d.push_back({ p + "sweep", n + "Sweep", ParamKind::Float, 2, 300, 40, 40, "ms", {} });
            d.push_back({ p + "tone", n + "Tone", ParamKind::Float, -100, 100, sd.tone, 0, "", {} });
            d.push_back({ p + "click", n + "Click", ParamKind::Float, 0, 100, 30, 0, "%", {} });
            d.push_back({ p + "noise", n + "Noise", ParamKind::Float, 0, 100, 20, 0, "%", {} });
            d.push_back({ p + "drive", n + "Drive", ParamKind::Float, 0, 100, 0, 0, "%", {} });
            d.push_back({ p + "level", n + "Level", ParamKind::Float, -60, 12, sd.level, 0, "dB", {} });
            d.push_back({ p + "pan", n + "Pan", ParamKind::Float, -100, 100, sd.pan, 0, "", {} });
            d.push_back({ p + "choke", n + "Choke", ParamKind::Choice, 0, 4, (float) sd.choke, 0, "", { "Off", "A", "B", "C", "D" } });
        }
        std::vector<std::string> chrom { "Off" };
        for (int s = 0; s < kNumSlots; ++s) chrom.push_back("Slot " + std::to_string(s + 1));
        d.push_back({ "velsens", "Velocity Sensitivity", ParamKind::Float, 0, 100, 70, 0, "%", {} });
        d.push_back({ "glide", "Glide", ParamKind::Float, 0, 500, 0, 80, "ms", {} });
        d.push_back({ "chromatic", "Chromatic Slot", ParamKind::Choice, 0, (float) kNumSlots, 8, 0, "", chrom });
        d.push_back({ "drive", "Bus Drive", ParamKind::Float, 0, 100, 0, 0, "%", {} });
        d.push_back({ "comp", "Bus Comp", ParamKind::Float, 0, 100, 20, 0, "%", {} });
        d.push_back({ "output", "Output", ParamKind::Float, -36, 12, -3, 0, "dB", {} });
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
} // namespace dsl
