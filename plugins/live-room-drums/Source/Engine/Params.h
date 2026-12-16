// Parameter table shared by the processor, presets and tests. Pure C++.
#pragma once
#include <string>
#include <vector>

namespace lrd
{
// The kit's eight drums. Each has its own close mic and voice pool.
enum Drum
{
    D_KICK, D_SNARE, D_TOM1, D_TOM2, D_TOM3, D_HAT, D_CRASH, D_RIDE,
    kNumDrums
};

// Articulations a MIDI note can trigger.
enum Art
{
    A_KICK, A_SNARE, A_RIMSHOT, A_SIDESTICK, A_TOM1, A_TOM2, A_TOM3,
    A_HAT_CLOSED, A_HAT_PEDAL, A_HAT_OPEN, A_HAT_HALF, A_CRASH, A_RIDE, A_RIDE_BELL,
    kNumArts
};

inline Drum drumOf(int art)
{
    static const Drum d[kNumArts] = { D_KICK, D_SNARE, D_SNARE, D_SNARE, D_TOM1, D_TOM2, D_TOM3,
                                      D_HAT, D_HAT, D_HAT, D_HAT, D_CRASH, D_RIDE, D_RIDE };
    return art >= 0 && art < kNumArts ? d[art] : D_KICK;
}

// General MIDI drum map. Returns -1 for notes the kit doesn't play.
inline int artForNote(int note)
{
    switch (note)
    {
        case 35: case 36: return A_KICK;
        case 37: return A_SIDESTICK;
        case 38: return A_SNARE;
        case 39: return A_SIDESTICK; // hand clap slot: closest thing on an acoustic kit
        case 40: return A_RIMSHOT;
        case 41: case 43: return A_TOM3;
        case 45: case 47: return A_TOM2;
        case 48: case 50: return A_TOM1;
        case 42: return A_HAT_CLOSED;
        case 44: return A_HAT_PEDAL;
        case 46: return A_HAT_OPEN;
        case 49: case 52: case 55: case 57: return A_CRASH;
        case 51: case 59: return A_RIDE;
        case 53: return A_RIDE_BELL;
        default: return -1;
    }
}

// The note the UI pads and the groove player send for each articulation.
inline int noteForArt(int art)
{
    static const int n[kNumArts] = { 36, 38, 40, 37, 48, 45, 43, 42, 44, 46, 42, 49, 51, 53 };
    return art >= 0 && art < kNumArts ? n[art] : 36;
}

inline const std::vector<std::string>& drumNames()
{
    static const std::vector<std::string> n { "Kick", "Snare", "Tom 1", "Tom 2", "Floor Tom", "Hi-Hat", "Crash", "Ride" };
    return n;
}
inline const std::vector<std::string>& drumIds()
{
    static const std::vector<std::string> n { "kick", "snare", "tom1", "tom2", "tom3", "hat", "crash", "ride" };
    return n;
}
// Name of each drum's "character" knob.
inline const std::vector<std::string>& drumCharNames()
{
    static const std::vector<std::string> n { "Beater", "Wires", "Attack", "Attack", "Attack", "Sizzle", "Wash", "Wash" };
    return n;
}

// Stereo stems. Each can go to its own output when Separate Outs is on.
enum Stem { ST_KICK, ST_SNARE, ST_TOMS, ST_CYMBALS, ST_OVERHEADS, ST_ROOM, kNumStems };
inline const std::vector<std::string>& stemNames()
{
    static const std::vector<std::string> n { "Kick", "Snare", "Toms", "Cymbals", "Overheads", "Room" };
    return n;
}
inline int stemOf(int drum)
{
    switch (drum)
    {
        case D_KICK: return ST_KICK;
        case D_SNARE: return ST_SNARE;
        case D_TOM1: case D_TOM2: case D_TOM3: return ST_TOMS;
        default: return ST_CYMBALS;
    }
}

enum GlobalParam
{
    G_CLOSE, G_OH, G_ROOM, G_ROOM_SIZE, G_ROOM_COMP, G_ROOM_TONE, G_OH_WIDTH, G_BLEED,
    G_GLUE, G_OUTPUT, G_HUM_VEL, G_HUM_TIME, G_VEL_CURVE, G_PERSPECTIVE, G_SEP_OUTS, G_HAT_CC,
    G_GROOVE, G_GROOVE_PLAY, G_GROOVE_VEL, G_GROOVE_SWING,
    kNumGlobal
};

enum DrumParam
{
    P_LEVEL, P_PAN, P_TUNE, P_DECAY, P_TONE, P_CHAR, P_COMP, P_BLEED, P_OH, P_ROOM, P_MUTE, P_SOLO,
    kNumDrumParams
};

constexpr int kNumParams = kNumGlobal + kNumDrums * kNumDrumParams;
inline constexpr int drumParam(int drum, int p) { return kNumGlobal + drum * kNumDrumParams + p; }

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

const std::vector<std::string>& grooveNames(); // Grooves.cpp

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> defs = []
    {
        std::vector<ParamDef> d;
        d.push_back({ "close", "Close Mics", ParamKind::Float, -60, 12, 0, 0, "dB", {} });
        d.push_back({ "oh", "Overheads", ParamKind::Float, -60, 12, -4, 0, "dB", {} });
        d.push_back({ "room", "Room Mics", ParamKind::Float, -60, 12, -8, 0, "dB", {} });
        d.push_back({ "roomsize", "Room Size", ParamKind::Float, 0, 100, 45, 0, "%", {} });
        d.push_back({ "roomcomp", "Room Crush", ParamKind::Float, 0, 100, 30, 0, "%", {} });
        d.push_back({ "roomtone", "Room Tone", ParamKind::Float, -100, 100, 0, 0, "", {} });
        d.push_back({ "ohwidth", "OH Width", ParamKind::Float, 0, 150, 100, 0, "%", {} });
        d.push_back({ "bleed", "Mic Bleed", ParamKind::Float, 0, 200, 100, 0, "%", {} });
        d.push_back({ "glue", "Kit Glue", ParamKind::Float, 0, 100, 0, 0, "%", {} });
        d.push_back({ "output", "Output", ParamKind::Float, -36, 12, 0, 0, "dB", {} });
        d.push_back({ "humvel", "Humanize Velocity", ParamKind::Float, 0, 100, 10, 0, "%", {} });
        d.push_back({ "humtime", "Humanize Timing", ParamKind::Float, 0, 30, 0, 0, "ms", {} });
        d.push_back({ "velcurve", "Velocity Curve", ParamKind::Float, -100, 100, 0, 0, "", {} });
        d.push_back({ "perspective", "Perspective", ParamKind::Choice, 0, 1, 0, 0, "", { "Drummer", "Audience" } });
        d.push_back({ "sepouts", "Separate Outs", ParamKind::Bool, 0, 1, 0, 0, "", {} });
        d.push_back({ "hatcc", "Hi-Hat CC4 Control", ParamKind::Bool, 0, 1, 1, 0, "", {} });
        d.push_back({ "groove", "Groove", ParamKind::Choice, 0, (float) grooveNames().size() - 1, 0, 0, "", grooveNames() });
        d.push_back({ "grooveplay", "Groove Play", ParamKind::Bool, 0, 1, 0, 0, "", {} });
        d.push_back({ "groovevel", "Groove Velocity", ParamKind::Float, 0, 150, 100, 0, "%", {} });
        d.push_back({ "grooveswing", "Groove Swing", ParamKind::Float, 0, 100, 0, 0, "%", {} });

        // default send levels follow where each drum sits relative to the overheads and room mics
        static const float pan[kNumDrums] = { 0, -12, -22, 18, 40, -42, -55, 52 };
        static const float oh[kNumDrums] = { 30, 60, 55, 55, 55, 70, 100, 90 };
        static const float room[kNumDrums] = { 70, 80, 70, 70, 75, 55, 80, 70 };
        static const float chr[kNumDrums] = { 50, 60, 50, 50, 50, 50, 50, 40 };
        static const float bleed[kNumDrums] = { 20, 45, 35, 35, 30, 40, 0, 0 };
        static const float level[kNumDrums] = { 0, 0, -1, -1, -1, -5, -6, -6 };
        static const float comp[kNumDrums] = { 30, 25, 15, 15, 15, 0, 0, 0 };
        for (int k = 0; k < kNumDrums; ++k)
        {
            const std::string p = drumIds()[(size_t) k] + "_";
            const std::string n = drumNames()[(size_t) k] + " ";
            d.push_back({ p + "level", n + "Level", ParamKind::Float, -60, 12, level[k], 0, "dB", {} });
            d.push_back({ p + "pan", n + "Pan", ParamKind::Float, -100, 100, pan[k], 0, "", {} });
            d.push_back({ p + "tune", n + "Tune", ParamKind::Float, -12, 12, 0, 0, "st", {} });
            d.push_back({ p + "decay", n + "Decay", ParamKind::Float, 20, 300, 100, 100, "%", {} });
            d.push_back({ p + "tone", n + "Tone", ParamKind::Float, -100, 100, 0, 0, "", {} });
            d.push_back({ p + "char", n + drumCharNames()[(size_t) k], ParamKind::Float, 0, 100, chr[k], 0, "%", {} });
            d.push_back({ p + "comp", n + "Comp", ParamKind::Float, 0, 100, comp[k], 0, "%", {} });
            d.push_back({ p + "bleed", n + "Bleed", ParamKind::Float, 0, 100, bleed[k], 0, "%", {} });
            d.push_back({ p + "oh", n + "OH Send", ParamKind::Float, 0, 100, oh[k], 0, "%", {} });
            d.push_back({ p + "room", n + "Room Send", ParamKind::Float, 0, 100, room[k], 0, "%", {} });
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
} // namespace lrd
