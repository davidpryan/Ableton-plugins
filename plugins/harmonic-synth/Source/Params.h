#pragma once
// JUCE-free parameter table for Harmonic Synth. The processor builds its APVTS layout from this table;
// the presets and the tests check against it, so ids, ranges and defaults live in one place.
#include <cmath>
#include <cstring>
#include <vector>

namespace hs
{
enum class Kind { Float, Choice, Bool };

struct ParamSpec
{
    const char* id;
    const char* name;
    Kind kind;
    float min, max, def;
    float centre;         // > 0: skew the range so this value sits mid-travel
    const char* label;    // unit
    const char* choices;  // '|' separated (Choice only)
};

// Indices into the table. The first eight are the ones Live shows first in Configure mode / on Push.
enum P
{
    pMorph, pCutoff, pReso, pTilt, pOddEven, pStretch, pDamping, pVolume,
    pPartials, pSource, pScan, pScanLoop, pPhase,
    pFiltType, pFiltEnv, pKeyTrack, pFiltVel,
    pEnvA, pEnvD, pEnvS, pEnvR, pEnvMorph,
    pAmpA, pAmpD, pAmpS, pAmpR, pVelAmp,
    pLfoShape, pLfoRate, pLfoSync, pLfoMorph, pLfoCut, pLfoPitch,
    pVoiceMode, pGlide, pDetune, pWidth, pTune, pFine, pBend,
    NumParams
};

inline const std::vector<ParamSpec>& paramSpecs()
{
    static const std::vector<ParamSpec> s = {
        { "morph",     "Morph",           Kind::Float, 0.f,    1.f,     0.f,    0.f,    "%",     nullptr },
        { "cutoff",    "Cutoff",          Kind::Float, 30.f,   20000.f, 16000.f,1500.f, "Hz",    nullptr },
        { "reso",      "Resonance",       Kind::Float, 0.f,    1.f,     0.15f,  0.f,    "%",     nullptr },
        { "tilt",      "Brightness",      Kind::Float, -12.f,  12.f,    0.f,    0.f,    "dBo",   nullptr },
        { "oddeven",   "Odd / Even",      Kind::Float, -1.f,   1.f,     0.f,    0.f,    "oe",    nullptr },
        { "stretch",   "Stretch",         Kind::Float, -1.f,   1.f,     0.f,    0.f,    "pm",    nullptr },
        { "damping",   "Damping",         Kind::Float, 0.f,    1.f,     0.f,    0.f,    "%",     nullptr },
        { "volume",    "Volume",          Kind::Float, -36.f,  6.f,     -6.f,   0.f,    "dB",    nullptr },

        { "partials",  "Partials",        Kind::Float, 1.f,    64.f,    64.f,   0.f,    "count", nullptr },
        { "source",    "Source",          Kind::Choice, 0.f,   1.f,     0.f,    0.f,    "",      "Draw A/B|Resynth" },
        { "scan",      "Scan Speed",      Kind::Float, 0.f,    4.f,     1.f,    1.f,    "scan",  nullptr },
        { "scanloop",  "Scan Loop",       Kind::Bool,  0.f,    1.f,     0.f,    0.f,    "",      nullptr },
        { "phase",     "Start Phase",     Kind::Choice, 0.f,   2.f,     1.f,    0.f,    "",      "Aligned|Spread|Random" },

        { "ftype",     "Filter Type",     Kind::Choice, 0.f,   4.f,     1.f,    0.f,    "",      "Off|Low Pass|Band Pass|High Pass|Comb" },
        { "fenv",      "Filter Env",      Kind::Float, -1.f,   1.f,     0.f,    0.f,    "pm",    nullptr },
        { "keytrack",  "Key Track",       Kind::Float, 0.f,    1.f,     0.5f,   0.f,    "%",     nullptr },
        { "fvel",      "Vel > Cutoff",    Kind::Float, 0.f,    1.f,     0.f,    0.f,    "%",     nullptr },

        { "envattack", "Mod Attack",      Kind::Float, 0.5f,   8000.f,  5.f,    200.f,  "ms",    nullptr },
        { "envdecay",  "Mod Decay",       Kind::Float, 10.f,   8000.f,  600.f,  600.f,  "ms",    nullptr },
        { "envsustain","Mod Sustain",     Kind::Float, 0.f,    1.f,     0.f,    0.f,    "%",     nullptr },
        { "envrelease","Mod Release",     Kind::Float, 5.f,    8000.f,  400.f,  400.f,  "ms",    nullptr },
        { "envmorph",  "Env > Morph",     Kind::Float, -1.f,   1.f,     0.f,    0.f,    "pm",    nullptr },

        { "ampattack", "Amp Attack",      Kind::Float, 0.5f,   8000.f,  3.f,    200.f,  "ms",    nullptr },
        { "ampdecay",  "Amp Decay",       Kind::Float, 10.f,   8000.f,  800.f,  600.f,  "ms",    nullptr },
        { "ampsustain","Amp Sustain",     Kind::Float, 0.f,    1.f,     1.f,    0.f,    "%",     nullptr },
        { "amprelease","Amp Release",     Kind::Float, 5.f,    8000.f,  250.f,  400.f,  "ms",    nullptr },
        { "velamp",    "Vel > Amp",       Kind::Float, 0.f,    1.f,     0.5f,   0.f,    "%",     nullptr },

        { "lfoshape",  "LFO Shape",       Kind::Choice, 0.f,   4.f,     0.f,    0.f,    "",      "Sine|Triangle|Saw|Square|S&H" },
        { "lforate",   "LFO Rate",        Kind::Float, 0.02f,  20.f,    1.f,    1.5f,   "Hz",    nullptr },
        { "lfosync",   "LFO Sync",        Kind::Choice, 0.f,   11.f,    0.f,    0.f,    "",      "Free|4/1|2/1|1/1|1/2|1/4|1/8|1/16|1/4T|1/8T|1/4D|1/8D" },
        { "lfomorph",  "LFO > Morph",     Kind::Float, -1.f,   1.f,     0.f,    0.f,    "pm",    nullptr },
        { "lfocut",    "LFO > Cutoff",    Kind::Float, -1.f,   1.f,     0.f,    0.f,    "pm",    nullptr },
        { "lfopitch",  "LFO > Pitch",     Kind::Float, 0.f,    1.f,     0.f,    0.f,    "%",     nullptr },

        { "voicemode", "Voice Mode",      Kind::Choice, 0.f,   2.f,     0.f,    0.f,    "",      "Poly|Mono|Legato" },
        { "glide",     "Glide",           Kind::Float, 0.f,    2000.f,  0.f,    200.f,  "ms",    nullptr },
        { "detune",    "Detune",          Kind::Float, 0.f,    1.f,     0.f,    0.f,    "%",     nullptr },
        { "width",     "Width",           Kind::Float, 0.f,    1.f,     0.35f,  0.f,    "%",     nullptr },
        { "tune",      "Tune",            Kind::Float, -24.f,  24.f,    0.f,    0.f,    "st",    nullptr },
        { "fine",      "Fine",            Kind::Float, -100.f, 100.f,   0.f,    0.f,    "ct",    nullptr },
        { "bend",      "Bend Range",      Kind::Float, 0.f,    24.f,    2.f,    0.f,    "st",    nullptr },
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

enum FilterType { FiltOff, FiltLP, FiltBP, FiltHP, FiltComb };
enum VoiceMode { Poly, Mono, Legato };

struct Params
{
    float morph = 0, cutoff = 16000, reso = 0.15f, tilt = 0, oddEven = 0, stretch = 0, damping = 0, volumeDb = -6;
    int partials = 64, source = 0; float scan = 1; bool scanLoop = false; int phase = 1;
    int filtType = FiltLP; float filtEnv = 0, keyTrack = 0.5f, filtVel = 0;
    float envA = 5, envD = 600, envS = 0, envR = 400, envMorph = 0;
    float ampA = 3, ampD = 800, ampS = 1, ampR = 250, velAmp = 0.5f;
    int lfoShape = 0; float lfoRate = 1; int lfoSync = 0; float lfoMorph = 0, lfoCut = 0, lfoPitch = 0;
    int voiceMode = Poly; float glideMs = 0, detune = 0, width = 0.35f, tune = 0, fine = 0, bend = 2;
};

inline Params paramsFromValues (const float* v)
{
    auto i = [v] (int k) { return (int) std::lround (v[k]); };
    Params p;
    p.morph = v[pMorph]; p.cutoff = v[pCutoff]; p.reso = v[pReso]; p.tilt = v[pTilt]; p.oddEven = v[pOddEven];
    p.stretch = v[pStretch]; p.damping = v[pDamping]; p.volumeDb = v[pVolume];
    p.partials = i (pPartials); p.source = i (pSource); p.scan = v[pScan]; p.scanLoop = v[pScanLoop] > 0.5f; p.phase = i (pPhase);
    p.filtType = i (pFiltType); p.filtEnv = v[pFiltEnv]; p.keyTrack = v[pKeyTrack]; p.filtVel = v[pFiltVel];
    p.envA = v[pEnvA]; p.envD = v[pEnvD]; p.envS = v[pEnvS]; p.envR = v[pEnvR]; p.envMorph = v[pEnvMorph];
    p.ampA = v[pAmpA]; p.ampD = v[pAmpD]; p.ampS = v[pAmpS]; p.ampR = v[pAmpR]; p.velAmp = v[pVelAmp];
    p.lfoShape = i (pLfoShape); p.lfoRate = v[pLfoRate]; p.lfoSync = i (pLfoSync);
    p.lfoMorph = v[pLfoMorph]; p.lfoCut = v[pLfoCut]; p.lfoPitch = v[pLfoPitch];
    p.voiceMode = i (pVoiceMode); p.glideMs = v[pGlide]; p.detune = v[pDetune]; p.width = v[pWidth];
    p.tune = (float) i (pTune); p.fine = v[pFine]; p.bend = (float) i (pBend);
    return p;
}
} // namespace hs
