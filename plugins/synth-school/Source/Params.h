#pragma once
// JUCE-free parameter table for Synth School. The processor builds its APVTS layout from this table;
// lessons, challenges, presets and tests all refer to parameters by id, so ids, ranges and defaults live here.
#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

namespace ss
{
enum class Kind { Float, Choice, Bool };

struct ParamSpec
{
    const char* id;
    const char* name;
    Kind kind;
    float min, max, def;
    float centre;         // > 0: skew the range so this value sits mid-travel
    float step;           // > 0: stepped (integers)
    const char* label;    // unit
    const char* choices;  // '|' separated (Choice only)
};

enum P
{
    pO1Wave, pO1Pw, pO1Oct, pO2Wave, pO2Oct, pO2Detune, pMix, pSub, pNoise,
    pFType, pCutoff, pRes, pEnvAmt, pKeyTrack,
    pAmpA, pAmpD, pAmpS, pAmpR, pFltA, pFltD, pFltS, pFltR,
    pLfoShape, pLfoRate, pLfoDepth, pLfoDest,
    pMono, pGlide, pVolume,
    NumParams
};

inline const std::vector<ParamSpec>& paramSpecs()
{
    static const std::vector<ParamSpec> s = {
        { "o1wave",   "Osc 1 Wave",     Kind::Choice, 0.f,   3.f,     2.f,    0.f,   0.f, "",     "Sine|Triangle|Saw|Square" },
        { "o1pw",     "Pulse Width",    Kind::Float,  0.05f, 0.95f,   0.5f,   0.f,   0.f, "%",    nullptr },
        { "o1oct",    "Osc 1 Octave",   Kind::Float,  -2.f,  2.f,     0.f,    0.f,   1.f, "oct",  nullptr },
        { "o2wave",   "Osc 2 Wave",     Kind::Choice, 0.f,   3.f,     2.f,    0.f,   0.f, "",     "Sine|Triangle|Saw|Square" },
        { "o2oct",    "Osc 2 Octave",   Kind::Float,  -2.f,  2.f,     0.f,    0.f,   1.f, "oct",  nullptr },
        { "o2detune", "Osc 2 Detune",   Kind::Float,  -100.f, 100.f,  0.f,    0.f,   0.f, "ct",   nullptr },
        { "mix",      "Osc 2 Level",    Kind::Float,  0.f,   1.f,     0.f,    0.f,   0.f, "%",    nullptr },
        { "sub",      "Sub Osc",        Kind::Float,  0.f,   1.f,     0.f,    0.f,   0.f, "%",    nullptr },
        { "noise",    "Noise",          Kind::Float,  0.f,   1.f,     0.f,    0.f,   0.f, "%",    nullptr },

        { "ftype",    "Filter Type",    Kind::Choice, 0.f,   2.f,     0.f,    0.f,   0.f, "",     "Low-pass|High-pass|Band-pass" },
        { "cutoff",   "Cutoff",         Kind::Float,  20.f,  20000.f, 20000.f, 1000.f, 0.f, "Hz",  nullptr },
        { "res",      "Resonance",      Kind::Float,  0.f,   1.f,     0.f,    0.f,   0.f, "%",    nullptr },
        { "envamt",   "Filter Env Amt", Kind::Float,  -8.f,  8.f,     0.f,    0.f,   0.f, "oct",  nullptr },
        { "keytrack", "Key Track",      Kind::Float,  0.f,   1.f,     0.f,    0.f,   0.f, "%",    nullptr },

        { "ampa",     "Amp Attack",     Kind::Float,  0.5f,  5000.f,  2.f,    80.f,  0.f, "ms",   nullptr },
        { "ampd",     "Amp Decay",      Kind::Float,  5.f,   5000.f,  300.f,  300.f, 0.f, "ms",   nullptr },
        { "amps",     "Amp Sustain",    Kind::Float,  0.f,   1.f,     1.f,    0.f,   0.f, "%",    nullptr },
        { "ampr",     "Amp Release",    Kind::Float,  2.f,   8000.f,  150.f,  300.f, 0.f, "ms",   nullptr },
        { "flta",     "Filter Attack",  Kind::Float,  0.5f,  5000.f,  2.f,    80.f,  0.f, "ms",   nullptr },
        { "fltd",     "Filter Decay",   Kind::Float,  5.f,   5000.f,  300.f,  300.f, 0.f, "ms",   nullptr },
        { "flts",     "Filter Sustain", Kind::Float,  0.f,   1.f,     0.5f,   0.f,   0.f, "%",    nullptr },
        { "fltr",     "Filter Release", Kind::Float,  2.f,   8000.f,  150.f,  300.f, 0.f, "ms",   nullptr },

        { "lfoshape", "LFO Shape",      Kind::Choice, 0.f,   4.f,     0.f,    0.f,   0.f, "",     "Sine|Triangle|Saw|Square|Sample & Hold" },
        { "lforate",  "LFO Rate",       Kind::Float,  0.05f, 30.f,    5.f,    4.f,   0.f, "Hz",   nullptr },
        { "lfodepth", "LFO Depth",      Kind::Float,  0.f,   1.f,     0.f,    0.f,   0.f, "%",    nullptr },
        { "lfodest",  "LFO Target",     Kind::Choice, 0.f,   3.f,     0.f,    0.f,   0.f, "",     "Pitch|Cutoff|Amp|Pulse Width" },

        { "mono",     "Mono",           Kind::Bool,   0.f,   1.f,     0.f,    0.f,   0.f, "",     nullptr },
        { "glide",    "Glide",          Kind::Float,  0.f,   1000.f,  0.f,    100.f, 0.f, "ms",   nullptr },
        { "volume",   "Volume",         Kind::Float,  -36.f, 6.f,     -10.f,  0.f,   0.f, "dB",   nullptr },
    };
    return s;
}

inline int findParam (const char* id)
{
    const auto& s = paramSpecs();
    for (size_t k = 0; k < s.size(); ++k) if (std::strcmp (s[k].id, id) == 0) return (int) k;
    return -1;
}

inline void defaultValues (float* v)
{
    const auto& s = paramSpecs();
    for (size_t k = 0; k < s.size(); ++k) v[k] = s[k].def;
}

struct Params
{
    int o1Wave = 2; float o1Pw = 0.5f; int o1Oct = 0;
    int o2Wave = 2; int o2Oct = 0; float o2Detune = 0, mix = 0, sub = 0, noise = 0;
    int fType = 0; float cutoff = 20000, res = 0, envAmt = 0, keyTrack = 0;
    float ampA = 2, ampD = 300, ampS = 1, ampR = 150, fltA = 2, fltD = 300, fltS = 0.5f, fltR = 150;
    int lfoShape = 0; float lfoRate = 5, lfoDepth = 0; int lfoDest = 0;
    bool mono = false; float glideMs = 0, volumeDb = -10;
};

inline Params paramsFromValues (const float* v)
{
    auto i = [v] (int k) { return (int) std::lround (v[k]); };
    Params p;
    p.o1Wave = i (pO1Wave); p.o1Pw = v[pO1Pw]; p.o1Oct = i (pO1Oct);
    p.o2Wave = i (pO2Wave); p.o2Oct = i (pO2Oct); p.o2Detune = v[pO2Detune]; p.mix = v[pMix]; p.sub = v[pSub]; p.noise = v[pNoise];
    p.fType = i (pFType); p.cutoff = v[pCutoff]; p.res = v[pRes]; p.envAmt = v[pEnvAmt]; p.keyTrack = v[pKeyTrack];
    p.ampA = v[pAmpA]; p.ampD = v[pAmpD]; p.ampS = v[pAmpS]; p.ampR = v[pAmpR];
    p.fltA = v[pFltA]; p.fltD = v[pFltD]; p.fltS = v[pFltS]; p.fltR = v[pFltR];
    p.lfoShape = i (pLfoShape); p.lfoRate = v[pLfoRate]; p.lfoDepth = v[pLfoDepth]; p.lfoDest = i (pLfoDest);
    p.mono = v[pMono] > 0.5f; p.glideMs = v[pGlide]; p.volumeDb = v[pVolume];
    return p;
}

// A list of "id = value" overrides applied on top of the defaults (used by presets, lesson starts and challenge targets).
using Overrides = std::vector<std::pair<const char*, float>>;

inline void applyOverrides (float* v, const Overrides& o)
{
    for (auto& kv : o)
        if (const int k = findParam (kv.first); k >= 0) v[k] = kv.second;
}

inline Params paramsFromOverrides (const Overrides& o)
{
    float v[NumParams];
    defaultValues (v);
    applyOverrides (v, o);
    return paramsFromValues (v);
}
} // namespace ss
