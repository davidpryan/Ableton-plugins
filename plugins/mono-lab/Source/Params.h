#pragma once
// JUCE-free parameter table for Mono Lab. The processor builds its APVTS layout from this table;
// the presets and the tests check against it, so ids, ranges and defaults live in one place.
#include <cmath>
#include <cstring>
#include <vector>

namespace ml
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
    pCutoff, pReso, pEnvMod, pDecay, pAccent, pGlide, pDrive, pVolume,
    pWave, pPw, pSub, pNoise, pTune, pFine,
    pModel, pFDrive, pKeyTrack, pFAttack, pFSustain, pFRelease,
    pAAttack, pADecay, pASustain, pARelease,
    pGlideMode, pTrigMode,
    pLfoShape, pLfoRate, pLfoSync, pLfoCut, pLfoPitch, pLfoPw,
    pDriveType, pDlyOn, pDlyTime, pDlyFb, pDlyMix, pDlyTone,
    pSeqMode, pSeqRate, pSeqLen, pSwing, pSeqGate, pSeqRoot,
    NumParams
};

inline const std::vector<ParamSpec>& paramSpecs()
{
    static const std::vector<ParamSpec> s = {
        { "cutoff",    "Cutoff",          Kind::Float, 20.f,   18000.f, 500.f,  600.f,  "Hz",   nullptr },
        { "reso",      "Resonance",       Kind::Float, 0.f,    1.f,     0.6f,   0.f,    "%",    nullptr },
        { "envmod",    "Env Mod",         Kind::Float, 0.f,    1.f,     0.5f,   0.f,    "%",    nullptr },
        { "decay",     "Decay",           Kind::Float, 30.f,   3000.f,  350.f,  400.f,  "ms",   nullptr },
        { "accent",    "Accent",          Kind::Float, 0.f,    1.f,     0.5f,   0.f,    "%",    nullptr },
        { "glide",     "Glide",           Kind::Float, 0.f,    2000.f,  60.f,   200.f,  "ms",   nullptr },
        { "drive",     "Drive",           Kind::Float, 0.f,    1.f,     0.f,    0.f,    "%",    nullptr },
        { "volume",    "Volume",          Kind::Float, -36.f,  6.f,     -6.f,   0.f,    "dB",   nullptr },

        { "wave",      "Wave",            Kind::Float, 0.f,    1.f,     0.f,    0.f,    "wave", nullptr },
        { "pw",        "Pulse Width",     Kind::Float, 0.05f,  0.95f,   0.5f,   0.f,    "%",    nullptr },
        { "sub",       "Sub Osc",         Kind::Float, 0.f,    1.f,     0.f,    0.f,    "%",    nullptr },
        { "noise",     "Noise",           Kind::Float, 0.f,    1.f,     0.f,    0.f,    "%",    nullptr },
        { "tune",      "Tune",            Kind::Float, -24.f,  24.f,    0.f,    0.f,    "st",   nullptr },
        { "fine",      "Fine",            Kind::Float, -100.f, 100.f,   0.f,    0.f,    "ct",   nullptr },

        { "model",     "Filter Model",    Kind::Choice, 0.f,   2.f,     2.f,    0.f,    "",     "Ladder 24|Ladder 12|Diode Acid" },
        { "fdrive",    "Filter Drive",    Kind::Float, 0.f,    1.f,     0.25f,  0.f,    "%",    nullptr },
        { "keytrack",  "Key Track",       Kind::Float, 0.f,    1.f,     0.3f,   0.f,    "%",    nullptr },
        { "fattack",   "Filter Attack",   Kind::Float, 0.5f,   2000.f,  1.f,    50.f,   "ms",   nullptr },
        { "fsustain",  "Filter Sustain",  Kind::Float, 0.f,    1.f,     0.f,    0.f,    "%",    nullptr },
        { "frelease",  "Filter Release",  Kind::Float, 5.f,    4000.f,  150.f,  300.f,  "ms",   nullptr },

        { "aattack",   "Amp Attack",      Kind::Float, 0.5f,   2000.f,  1.f,    50.f,   "ms",   nullptr },
        { "adecay",    "Amp Decay",       Kind::Float, 10.f,   4000.f,  800.f,  500.f,  "ms",   nullptr },
        { "asustain",  "Amp Sustain",     Kind::Float, 0.f,    1.f,     0.7f,   0.f,    "%",    nullptr },
        { "arelease",  "Amp Release",     Kind::Float, 5.f,    4000.f,  25.f,   300.f,  "ms",   nullptr },

        { "glidemode", "Glide Mode",      Kind::Choice, 0.f,   1.f,     0.f,    0.f,    "",     "Legato|Always" },
        { "trigmode",  "Trigger",         Kind::Choice, 0.f,   1.f,     1.f,    0.f,    "",     "Retrigger|Legato" },

        { "lfoshape",  "LFO Shape",       Kind::Choice, 0.f,   4.f,     0.f,    0.f,    "",     "Sine|Triangle|Saw|Square|S&H" },
        { "lforate",   "LFO Rate",        Kind::Float, 0.05f,  20.f,    2.f,    2.f,    "Hz",   nullptr },
        { "lfosync",   "LFO Sync",        Kind::Choice, 0.f,   10.f,    0.f,    0.f,    "",     "Free|1/1|1/2|1/4|1/8|1/16|1/4T|1/8T|1/16T|1/4D|1/8D" },
        { "lfocut",    "LFO > Cutoff",    Kind::Float, -1.f,   1.f,     0.f,    0.f,    "%",    nullptr },
        { "lfopitch",  "LFO > Pitch",     Kind::Float, 0.f,    1.f,     0.f,    0.f,    "%",    nullptr },
        { "lfopw",     "LFO > PW",        Kind::Float, 0.f,    1.f,     0.f,    0.f,    "%",    nullptr },

        { "drivetype", "Drive Type",      Kind::Choice, 0.f,   2.f,     0.f,    0.f,    "",     "Overdrive|Distortion|Fuzz" },
        { "dlyon",     "Delay On",        Kind::Bool,  0.f,    1.f,     0.f,    0.f,    "",     nullptr },
        { "dlytime",   "Delay Time",      Kind::Choice, 0.f,   5.f,     2.f,    0.f,    "",     "1/16|1/8|3/16|1/4|3/8|1/2" },
        { "dlyfb",     "Delay Feedback",  Kind::Float, 0.f,    0.95f,   0.4f,   0.f,    "%",    nullptr },
        { "dlymix",    "Delay Mix",       Kind::Float, 0.f,    1.f,     0.25f,  0.f,    "%",    nullptr },
        { "dlytone",   "Delay Tone",      Kind::Float, 500.f,  16000.f, 4000.f, 3000.f, "Hz",   nullptr },

        { "seqmode",   "Sequencer",       Kind::Choice, 0.f,   2.f,     0.f,    0.f,    "",     "Off|Play on Key|Play with Host" },
        { "seqrate",   "Seq Rate",        Kind::Choice, 0.f,   3.f,     1.f,    0.f,    "",     "1/8|1/16|1/16T|1/32" },
        { "seqlen",    "Seq Length",      Kind::Float, 1.f,    16.f,    16.f,   0.f,    "steps",nullptr },
        { "swing",     "Swing",           Kind::Float, 0.f,    0.5f,    0.f,    0.f,    "swing",nullptr },
        { "seqgate",   "Seq Gate",        Kind::Float, 0.1f,   1.f,     0.55f,  0.f,    "%",    nullptr },
        { "seqroot",   "Seq Root",        Kind::Float, 24.f,   60.f,    36.f,   0.f,    "note", nullptr },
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
    float cutoff = 500, reso = 0.6f, envMod = 0.5f, decayMs = 350, accent = 0.5f, glideMs = 60, drive = 0, volumeDb = -6;
    float wave = 0, pw = 0.5f, sub = 0, noise = 0, tune = 0, fine = 0;
    int model = 2; float fDrive = 0.25f, keyTrack = 0.3f, fAttackMs = 1, fSustain = 0, fReleaseMs = 150;
    float aAttackMs = 1, aDecayMs = 800, aSustain = 0.7f, aReleaseMs = 25;
    int glideMode = 0, trigMode = 1;
    int lfoShape = 0; float lfoRate = 2; int lfoSync = 0; float lfoCut = 0, lfoPitch = 0, lfoPw = 0;
    int driveType = 0; bool dlyOn = false; int dlyTime = 2; float dlyFb = 0.4f, dlyMix = 0.25f, dlyTone = 4000;
    int seqMode = 0, seqRate = 1, seqLen = 16; float swing = 0, seqGate = 0.55f; int seqRoot = 36;
};

inline Params paramsFromValues (const float* v)
{
    auto i = [v] (int k) { return (int) std::lround (v[k]); };
    Params p;
    p.cutoff = v[pCutoff]; p.reso = v[pReso]; p.envMod = v[pEnvMod]; p.decayMs = v[pDecay]; p.accent = v[pAccent];
    p.glideMs = v[pGlide]; p.drive = v[pDrive]; p.volumeDb = v[pVolume];
    p.wave = v[pWave]; p.pw = v[pPw]; p.sub = v[pSub]; p.noise = v[pNoise]; p.tune = (float) i (pTune); p.fine = v[pFine];
    p.model = i (pModel); p.fDrive = v[pFDrive]; p.keyTrack = v[pKeyTrack];
    p.fAttackMs = v[pFAttack]; p.fSustain = v[pFSustain]; p.fReleaseMs = v[pFRelease];
    p.aAttackMs = v[pAAttack]; p.aDecayMs = v[pADecay]; p.aSustain = v[pASustain]; p.aReleaseMs = v[pARelease];
    p.glideMode = i (pGlideMode); p.trigMode = i (pTrigMode);
    p.lfoShape = i (pLfoShape); p.lfoRate = v[pLfoRate]; p.lfoSync = i (pLfoSync);
    p.lfoCut = v[pLfoCut]; p.lfoPitch = v[pLfoPitch]; p.lfoPw = v[pLfoPw];
    p.driveType = i (pDriveType); p.dlyOn = v[pDlyOn] > 0.5f; p.dlyTime = i (pDlyTime);
    p.dlyFb = v[pDlyFb]; p.dlyMix = v[pDlyMix]; p.dlyTone = v[pDlyTone];
    p.seqMode = i (pSeqMode); p.seqRate = i (pSeqRate); p.seqLen = i (pSeqLen); p.swing = v[pSwing];
    p.seqGate = v[pSeqGate]; p.seqRoot = i (pSeqRoot);
    return p;
}
} // namespace ml
