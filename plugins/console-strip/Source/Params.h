#pragma once
// JUCE-free parameter table for Console Strip. The processor builds its APVTS layout from this
// table, the presets and the tests check against it, so ids, ranges and defaults live in one place.
#include <vector>

namespace cs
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

// Indices into the table. The first eight are the ones Live shows first in Configure mode / Push.
enum P
{
    pCompThr, pCompRatio, pLfGain, pLmfGain, pHmfGain, pHfGain, pDrive, pOutput,
    pInput, pOrder,
    pGateOn, pGateMode, pGateThr, pGateRange, pGateAtk, pGateHold, pGateRel, pGateKey,
    pEqOn, pEqType, pHpf, pLpf, pLfFreq, pLfBell, pLmfFreq, pLmfQ, pHmfFreq, pHmfQ, pHfFreq, pHfBell,
    pPulOn, pPulLowFreq, pPulLowBoost, pPulLowAtten, pPulHighFreq, pPulHighBoost, pPulHighBw, pPulAttenSel, pPulHighAtten,
    pCompOn, pCompType, pCompAtk, pCompRel, pCompAuto, pCompMakeup, pCompMix, pCompScHp,
    pDriveOn, pDriveType, pDrivePos,
    NumParams
};

inline const std::vector<ParamSpec>& paramSpecs()
{
    static const std::vector<ParamSpec> s = {
        { "compthr",   "Comp Threshold", Kind::Float, -60.f, 0.f,   -18.f, 0.f,   "dB", nullptr },
        { "compratio", "Comp Ratio",     Kind::Float, 1.f,   20.f,  4.f,   4.f,   ":1", nullptr },
        { "lfgain",    "LF Gain",        Kind::Float, -15.f, 15.f,  0.f,   0.f,   "dB", nullptr },
        { "lmfgain",   "LMF Gain",       Kind::Float, -15.f, 15.f,  0.f,   0.f,   "dB", nullptr },
        { "hmfgain",   "HMF Gain",       Kind::Float, -15.f, 15.f,  0.f,   0.f,   "dB", nullptr },
        { "hfgain",    "HF Gain",        Kind::Float, -15.f, 15.f,  0.f,   0.f,   "dB", nullptr },
        { "drive",     "Drive",          Kind::Float, 0.f,   1.f,   0.3f,  0.f,   "%",  nullptr },
        { "output",    "Output",         Kind::Float, -24.f, 12.f,  0.f,   0.f,   "dB", nullptr },

        { "input",     "Input",          Kind::Float, -24.f, 24.f,  0.f,   0.f,   "dB", nullptr },
        { "order",     "Order",          Kind::Choice, 0.f,  1.f,   0.f,   0.f,   "",   "Gate > EQ > Comp|Gate > Comp > EQ" },

        { "gateon",    "Gate On",        Kind::Bool,  0.f,   1.f,   0.f,   0.f,   "",   nullptr },
        { "gatemode",  "Gate Mode",      Kind::Choice, 0.f,  1.f,   0.f,   0.f,   "",   "Gate|Expander" },
        { "gatethr",   "Gate Threshold", Kind::Float, -80.f, 0.f,   -50.f, 0.f,   "dB", nullptr },
        { "gaterange", "Gate Range",     Kind::Float, -80.f, 0.f,   -60.f, 0.f,   "dB", nullptr },
        { "gateatk",   "Gate Attack",    Kind::Float, 0.05f, 50.f,  0.5f,  2.f,   "ms", nullptr },
        { "gatehold",  "Gate Hold",      Kind::Float, 0.f,   500.f, 40.f,  60.f,  "ms", nullptr },
        { "gaterel",   "Gate Release",   Kind::Float, 5.f,   2000.f,150.f, 150.f, "ms", nullptr },
        { "gatekey",   "Gate Key HPF",   Kind::Float, 20.f,  2000.f,20.f,  200.f, "Hz", nullptr },

        { "eqon",      "EQ On",          Kind::Bool,  0.f,   1.f,   1.f,   0.f,   "",   nullptr },
        { "eqtype",    "EQ Type",        Kind::Choice, 0.f,  1.f,   0.f,   0.f,   "",   "Brown (constant Q)|Black (proportional Q)" },
        { "hpf",       "High Pass",      Kind::Float, 10.f,  350.f, 10.f,  60.f,  "Hz", nullptr },
        { "lpf",       "Low Pass",       Kind::Float, 3000.f,22000.f,22000.f,9000.f,"Hz", nullptr },
        { "lffreq",    "LF Freq",        Kind::Float, 30.f,  450.f, 100.f, 100.f, "Hz", nullptr },
        { "lfbell",    "LF Bell",        Kind::Bool,  0.f,   1.f,   0.f,   0.f,   "",   nullptr },
        { "lmffreq",   "LMF Freq",       Kind::Float, 200.f, 2500.f,600.f, 700.f, "Hz", nullptr },
        { "lmfq",      "LMF Q",          Kind::Float, 0.5f,  2.5f,  0.7f,  1.1f,  "",   nullptr },
        { "hmffreq",   "HMF Freq",       Kind::Float, 600.f, 7000.f,2500.f,2000.f,"Hz", nullptr },
        { "hmfq",      "HMF Q",          Kind::Float, 0.5f,  2.5f,  0.7f,  1.1f,  "",   nullptr },
        { "hffreq",    "HF Freq",        Kind::Float, 1500.f,16000.f,8000.f,5000.f,"Hz", nullptr },
        { "hfbell",    "HF Bell",        Kind::Bool,  0.f,   1.f,   0.f,   0.f,   "",   nullptr },

        { "pulon",     "Passive On",      Kind::Bool,  0.f,   1.f,   0.f,   0.f,   "",   nullptr },
        { "pullowfreq","Passive Low Freq",Kind::Choice, 0.f,  3.f,   2.f,   0.f,   "",   "20 Hz|30 Hz|60 Hz|100 Hz" },
        { "pullowboost","Passive Low Boost",Kind::Float,0.f,  10.f,  0.f,   0.f,   "",   nullptr },
        { "pullowatten","Passive Low Atten",Kind::Float,0.f,  10.f,  0.f,   0.f,   "",   nullptr },
        { "pulhighfreq","Passive High Freq",Kind::Choice,0.f, 6.f,   4.f,   0.f,   "",   "3 kHz|4 kHz|5 kHz|8 kHz|10 kHz|12 kHz|16 kHz" },
        { "pulhighboost","Passive High Boost",Kind::Float,0.f,10.f,  0.f,   0.f,   "",   nullptr },
        { "pulhighbw", "Passive Bandwidth",Kind::Float,0.f,   10.f,  5.f,   0.f,   "",   nullptr },
        { "pulattensel","Passive Atten Sel",Kind::Choice,0.f, 2.f,   1.f,   0.f,   "",   "5 kHz|10 kHz|20 kHz" },
        { "pulhighatten","Passive High Atten",Kind::Float,0.f,10.f,  0.f,   0.f,   "",   nullptr },

        { "compon",    "Comp On",        Kind::Bool,  0.f,   1.f,   0.f,   0.f,   "",   nullptr },
        { "comptype",  "Comp Type",      Kind::Choice, 0.f,  2.f,   0.f,   0.f,   "",   "VCA (bus)|FET (fast)|Opto (smooth)" },
        { "compatk",   "Comp Attack",    Kind::Float, 0.02f, 100.f, 10.f,  5.f,   "ms", nullptr },
        { "comprel",   "Comp Release",   Kind::Float, 20.f,  2000.f,150.f, 200.f, "ms", nullptr },
        { "compauto",  "Comp Auto Release",Kind::Bool,0.f,   1.f,   0.f,   0.f,   "",   nullptr },
        { "compmakeup","Comp Makeup",    Kind::Float, 0.f,   24.f,  0.f,   0.f,   "dB", nullptr },
        { "compmix",   "Comp Mix",       Kind::Float, 0.f,   1.f,   1.f,   0.f,   "%",  nullptr },
        { "compschp",  "Comp SC HPF",    Kind::Float, 20.f,  300.f, 20.f,  80.f,  "Hz", nullptr },

        { "driveon",   "Drive On",       Kind::Bool,  0.f,   1.f,   0.f,   0.f,   "",   nullptr },
        { "drivetype", "Drive Type",     Kind::Choice, 0.f,  2.f,   0.f,   0.f,   "",   "Console|Tube|Tape" },
        { "drivepos",  "Drive Position", Kind::Choice, 0.f,  1.f,   1.f,   0.f,   "",   "Pre|Post" },
    };
    return s;
}

inline int findParam (const char* id)
{
    const auto& s = paramSpecs();
    for (size_t i = 0; i < s.size(); ++i)
    {
        const char* a = s[i].id; const char* b = id;
        while (*a != 0 && *a == *b) { ++a; ++b; }
        if (*a == 0 && *b == 0) return (int) i;
    }
    return -1;
}

// Plain values the engine runs on (choices as indices, bools as bool).
struct Params
{
    float inputDb = 0.f, outputDb = 0.f;
    int order = 0;

    bool gateOn = false; int gateMode = 0;
    float gateThr = -50.f, gateRange = -60.f, gateAtk = 0.5f, gateHold = 40.f, gateRel = 150.f, gateKey = 20.f;

    bool eqOn = true; int eqType = 0;
    float hpf = 10.f, lpf = 22000.f;
    float lfGain = 0.f, lfFreq = 100.f; bool lfBell = false;
    float lmfGain = 0.f, lmfFreq = 600.f, lmfQ = 0.7f;
    float hmfGain = 0.f, hmfFreq = 2500.f, hmfQ = 0.7f;
    float hfGain = 0.f, hfFreq = 8000.f; bool hfBell = false;

    bool pulOn = false; int pulLowFreq = 2; float pulLowBoost = 0.f, pulLowAtten = 0.f;
    int pulHighFreq = 4; float pulHighBoost = 0.f, pulHighBw = 5.f; int pulAttenSel = 1; float pulHighAtten = 0.f;

    bool compOn = false; int compType = 0;
    float compThr = -18.f, compRatio = 4.f, compAtk = 10.f, compRel = 150.f; bool compAuto = false;
    float compMakeup = 0.f, compMix = 1.f, compScHp = 20.f;

    bool driveOn = false; int driveType = 0; float drive = 0.3f; int drivePos = 1;
};

// v holds NumParams values in table order (real units).
inline Params paramsFromValues (const float* v)
{
    auto i = [v] (int k) { return (int) (v[k] + 0.5f); };
    auto b = [v] (int k) { return v[k] > 0.5f; };
    Params p;
    p.inputDb = v[pInput]; p.outputDb = v[pOutput]; p.order = i (pOrder);
    p.gateOn = b (pGateOn); p.gateMode = i (pGateMode); p.gateThr = v[pGateThr]; p.gateRange = v[pGateRange];
    p.gateAtk = v[pGateAtk]; p.gateHold = v[pGateHold]; p.gateRel = v[pGateRel]; p.gateKey = v[pGateKey];
    p.eqOn = b (pEqOn); p.eqType = i (pEqType); p.hpf = v[pHpf]; p.lpf = v[pLpf];
    p.lfGain = v[pLfGain]; p.lfFreq = v[pLfFreq]; p.lfBell = b (pLfBell);
    p.lmfGain = v[pLmfGain]; p.lmfFreq = v[pLmfFreq]; p.lmfQ = v[pLmfQ];
    p.hmfGain = v[pHmfGain]; p.hmfFreq = v[pHmfFreq]; p.hmfQ = v[pHmfQ];
    p.hfGain = v[pHfGain]; p.hfFreq = v[pHfFreq]; p.hfBell = b (pHfBell);
    p.pulOn = b (pPulOn); p.pulLowFreq = i (pPulLowFreq); p.pulLowBoost = v[pPulLowBoost]; p.pulLowAtten = v[pPulLowAtten];
    p.pulHighFreq = i (pPulHighFreq); p.pulHighBoost = v[pPulHighBoost]; p.pulHighBw = v[pPulHighBw];
    p.pulAttenSel = i (pPulAttenSel); p.pulHighAtten = v[pPulHighAtten];
    p.compOn = b (pCompOn); p.compType = i (pCompType); p.compThr = v[pCompThr]; p.compRatio = v[pCompRatio];
    p.compAtk = v[pCompAtk]; p.compRel = v[pCompRel]; p.compAuto = b (pCompAuto);
    p.compMakeup = v[pCompMakeup]; p.compMix = v[pCompMix]; p.compScHp = v[pCompScHp];
    p.driveOn = b (pDriveOn); p.driveType = i (pDriveType); p.drive = v[pDrive]; p.drivePos = i (pDrivePos);
    return p;
}

inline void defaultValues (float* v)
{
    const auto& s = paramSpecs();
    for (int k = 0; k < NumParams; ++k) v[k] = s[(size_t) k].def;
}
} // namespace cs
