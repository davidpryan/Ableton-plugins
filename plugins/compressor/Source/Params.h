#pragma once
// JUCE-free parameter table shared by the engine, the plug-in and the tests.
// Parameter IDs are part of the saved-state contract: NEVER rename or remove after release.
#include <cstring>
#include <string>
#include <vector>

namespace cmp
{
enum Kind { K_FLOAT = 0, K_BOOL = 1, K_CHOICE = 2, K_INT = 3 };

//      enum         id            name                    min    max    def   centre kind     unit  choices
#define CMP_MAIN(X) \
    X(cpThresh,   "cpThresh",   "Threshold",            -60.f,  0.f,  -18.f,  0.f,  K_FLOAT,  " dB", "") \
    X(cpRatio,    "cpRatio",    "Ratio",                  1.f, 100.f,   4.f,  6.f,  K_FLOAT,  "",    "") \
    X(cpAttack,   "cpAttack",   "Attack",              0.01f, 250.f,  10.f,  8.f,  K_FLOAT,  " ms", "") \
    X(cpRelease,  "cpRelease",  "Release",               5.f,5000.f, 120.f, 150.f,  K_FLOAT,  " ms", "") \
    X(cpMakeup,   "cpMakeup",   "Gain",                -24.f, 24.f,   0.f,  0.f,  K_FLOAT,  " dB", "") \
    X(cpKnee,     "cpKnee",     "Knee",                  0.f, 30.f,   6.f,  0.f,  K_FLOAT,  " dB", "") \
    X(cpStyle,    "cpStyle",    "Style",                 0.f,  7.f,   0.f,  0.f,  K_CHOICE, "",    "Clean|Classic|Opto|Vocal|Mastering|Bus|Punch|Pumping") \
    X(cpEnable,   "cpEnable",   "Compressor On",         0.f,  1.f,   1.f,  0.f,  K_BOOL,   "",    "") \
    X(cpAutoRel,  "cpAutoRel",  "Auto Release",          0.f,  1.f,   0.f,  0.f,  K_BOOL,   "",    "") \
    X(cpAutoGain, "cpAutoGain", "Auto Gain",             0.f,  1.f,   0.f,  0.f,  K_BOOL,   "",    "") \
    X(cpMix,      "cpMix",      "Comp Mix",              0.f,100.f, 100.f,  0.f,  K_FLOAT,  " %",  "") \
    X(cpRange,    "cpRange",    "Range",                 0.f, 60.f,  60.f,  0.f,  K_FLOAT,  " dB", "") \
    X(cpLookahead,"cpLookahead","Lookahead",             0.f, 20.f,   0.f,  0.f,  K_FLOAT,  " ms", "") \
    X(cpLink,     "cpLink",     "Stereo Link",           0.f,100.f, 100.f,  0.f,  K_FLOAT,  " %",  "") \
    X(cpChar,     "cpChar",     "Character",             0.f,100.f,  50.f,  0.f,  K_FLOAT,  " %",  "") \
    X(cpDetect,   "cpDetect",   "Detector",              0.f,  2.f,   0.f,  0.f,  K_CHOICE, "",    "Auto|Peak|RMS") \
    X(cpScExt,    "cpScExt",    "External Sidechain",    0.f,  1.f,   0.f,  0.f,  K_BOOL,   "",    "") \
    X(cpScHp,     "cpScHp",     "Sidechain HP",         20.f,1000.f, 20.f,120.f,  K_FLOAT,  " Hz", "") \
    X(cpScLp,     "cpScLp",     "Sidechain LP",       1000.f,20000.f,20000.f,6000.f,K_FLOAT, " Hz", "") \
    X(cpScListen, "cpScListen", "Sidechain Listen",      0.f,  1.f,   0.f,  0.f,  K_BOOL,   "",    "") \
    X(opPeak,     "opPeak",     "Peak Reduction",        0.f,100.f,  40.f,  0.f,  K_FLOAT,  "",    "") \
    X(opLimit,    "opLimit",    "Limit Mode",            0.f,  1.f,   0.f,  0.f,  K_BOOL,   "",    "") \
    X(opNoise,    "opNoise",    "Analog Noise",          0.f,  1.f,   0.f,  0.f,  K_BOOL,   "",    "") \
    X(busRatio,   "busRatio",   "Bus Ratio",             0.f,  2.f,   1.f,  0.f,  K_CHOICE, "",    "2:1|4:1|10:1") \
    X(busAttack,  "busAttack",  "Bus Attack",            0.f,  5.f,   2.f,  0.f,  K_CHOICE, "",    "0.1 ms|0.3 ms|1 ms|3 ms|10 ms|30 ms") \
    X(busRelease, "busRelease", "Bus Release",           0.f,  4.f,   4.f,  0.f,  K_CHOICE, "",    "0.1 s|0.3 s|0.6 s|1.2 s|Auto") \
    X(trEnable,   "trEnable",   "Transient On",          0.f,  1.f,   0.f,  0.f,  K_BOOL,   "",    "") \
    X(trAttack,   "trAttack",   "Transient Attack",   -100.f,100.f,   0.f,  0.f,  K_FLOAT,  " %",  "") \
    X(trSustain,  "trSustain",  "Transient Sustain",  -100.f,100.f,   0.f,  0.f,  K_FLOAT,  " %",  "") \
    X(trSpeed,    "trSpeed",    "Transient Speed",       0.f,100.f,  50.f,  0.f,  K_FLOAT,  " %",  "") \
    X(trScExt,    "trScExt",    "Transient Sidechain",   0.f,  1.f,   0.f,  0.f,  K_BOOL,   "",    "") \
    X(trOut,      "trOut",      "Transient Output",    -12.f, 12.f,   0.f,  0.f,  K_FLOAT,  " dB", "") \
    X(ckEnable,   "ckEnable",   "Clipper On",            0.f,  1.f,   0.f,  0.f,  K_BOOL,   "",    "") \
    X(ckDrive,    "ckDrive",    "Clip Drive",            0.f, 24.f,   0.f,  0.f,  K_FLOAT,  " dB", "") \
    X(ckCeiling,  "ckCeiling",  "Clip Ceiling",        -24.f,  0.f,  -0.3f, 0.f,  K_FLOAT,  " dB", "") \
    X(ckShape,    "ckShape",    "Clip Shape",            0.f,  5.f,   1.f,  0.f,  K_CHOICE, "",    "Hard|Soft|Cubic|Tube|Diode|Fold") \
    X(ckKnee,     "ckKnee",     "Clip Softness",         0.f,100.f,  50.f,  0.f,  K_FLOAT,  " %",  "") \
    X(ckOS,       "ckOS",       "Clip Oversampling",     0.f,  3.f,   2.f,  0.f,  K_CHOICE, "",    "Off|2x|4x|8x") \
    X(ckMix,      "ckMix",      "Clip Mix",              0.f,100.f, 100.f,  0.f,  K_FLOAT,  " %",  "") \
    X(mbEnable,   "mbEnable",   "Multiband On",          0.f,  1.f,   0.f,  0.f,  K_BOOL,   "",    "") \
    X(mbBands,    "mbBands",    "Bands",                 2.f,  8.f,   4.f,  0.f,  K_INT,    "",    "") \
    X(mbKnee,     "mbKnee",     "Band Knee",             0.f, 24.f,   6.f,  0.f,  K_FLOAT,  " dB", "") \
    X(mbX1,       "mbX1",       "Crossover 1",          30.f,18000.f,120.f,700.f, K_FLOAT,  " Hz", "") \
    X(mbX2,       "mbX2",       "Crossover 2",          30.f,18000.f,600.f,700.f, K_FLOAT,  " Hz", "") \
    X(mbX3,       "mbX3",       "Crossover 3",          30.f,18000.f,2500.f,700.f,K_FLOAT,  " Hz", "") \
    X(mbX4,       "mbX4",       "Crossover 4",          30.f,18000.f,6000.f,700.f,K_FLOAT,  " Hz", "") \
    X(mbX5,       "mbX5",       "Crossover 5",          30.f,18000.f,9000.f,700.f,K_FLOAT,  " Hz", "") \
    X(mbX6,       "mbX6",       "Crossover 6",          30.f,18000.f,12500.f,700.f,K_FLOAT, " Hz", "") \
    X(mbX7,       "mbX7",       "Crossover 7",          30.f,18000.f,16000.f,700.f,K_FLOAT, " Hz", "") \
    X(mix,        "mix",        "Mix",                   0.f,100.f, 100.f,  0.f,  K_FLOAT,  " %",  "") \
    X(inGain,     "inGain",     "Input",               -24.f, 24.f,   0.f,  0.f,  K_FLOAT,  " dB", "") \
    X(outGain,    "outGain",    "Output",              -24.f, 24.f,   0.f,  0.f,  K_FLOAT,  " dB", "") \
    X(msMode,     "msMode",     "Mid/Side",              0.f,  1.f,   0.f,  0.f,  K_BOOL,   "",    "") \
    X(bypass,     "bypass",     "Bypass",                0.f,  1.f,   0.f,  0.f,  K_BOOL,   "",    "") \
    X(mbPhase,    "mbPhase",    "Multiband Phase",       0.f,  1.f,   0.f,  0.f,  K_CHOICE, "",    "Minimum|Dynamic")

#define CMP_BAND(X, n) \
    X(mb##n##Thr,  "mb" #n "Thr",  "Band " #n " Threshold", -60.f, 0.f, -24.f, 0.f, K_FLOAT, " dB", "") \
    X(mb##n##Ratio,"mb" #n "Ratio","Band " #n " Ratio",       1.f,20.f,   3.f, 4.f, K_FLOAT, "",    "") \
    X(mb##n##Mode, "mb" #n "Mode", "Band " #n " Mode",        0.f, 2.f,   0.f, 0.f, K_CHOICE,"",    "Compress|Expand|Upward") \
    X(mb##n##Att,  "mb" #n "Att",  "Band " #n " Attack",    0.05f,250.f, 15.f, 15.f,K_FLOAT," ms", "") \
    X(mb##n##Rel,  "mb" #n "Rel",  "Band " #n " Release",     5.f,2000.f,150.f,150.f,K_FLOAT," ms","") \
    X(mb##n##Gain, "mb" #n "Gain", "Band " #n " Gain",      -18.f,18.f,   0.f, 0.f, K_FLOAT, " dB", "") \
    X(mb##n##Range,"mb" #n "Range","Band " #n " Range",       0.f,30.f,  30.f, 0.f, K_FLOAT, " dB", "") \
    X(mb##n##Solo, "mb" #n "Solo", "Band " #n " Solo",        0.f, 1.f,   0.f, 0.f, K_BOOL,  "",    "") \
    X(mb##n##Byp,  "mb" #n "Byp",  "Band " #n " Bypass",      0.f, 1.f,   0.f, 0.f, K_BOOL,  "",    "") \
    X(mb##n##Sc,   "mb" #n "Sc",   "Band " #n " Ext Sidechain",0.f,1.f,   0.f, 0.f, K_BOOL,  "",    "")

// Wave 2 (1.1.0): compressor models. Appended after the bands so existing state, automation and Push's first 8 are unchanged.
// cpModel "Style" (0) keeps the eight classic styles selected by cpStyle.
#define CMP_WAVE2(X) \
    X(cpModel,    "cpModel",    "Model",                 0.f,  4.f,   0.f,  0.f,  K_CHOICE, "",    "Style|FET|Vari-Mu|OTT|Drum Punch") \
    X(fetInput,   "fetInput",   "FET Input",           -12.f, 36.f,  12.f,  0.f,  K_FLOAT,  " dB", "") \
    X(fetOutput,  "fetOutput",  "FET Output",          -24.f, 24.f,   0.f,  0.f,  K_FLOAT,  " dB", "") \
    X(fetAttack,  "fetAttack",  "FET Attack",            1.f,  7.f,   3.f,  0.f,  K_FLOAT,  "",    "") \
    X(fetRelease, "fetRelease", "FET Release",           1.f,  7.f,   5.f,  0.f,  K_FLOAT,  "",    "") \
    X(fetRatio,   "fetRatio",   "FET Ratio",             0.f,  4.f,   0.f,  0.f,  K_CHOICE, "",    "4:1|8:1|12:1|20:1|All") \
    X(vmThresh,   "vmThresh",   "Vari-Mu Threshold",   -40.f,  0.f, -18.f,  0.f,  K_FLOAT,  " dB", "") \
    X(vmTime,     "vmTime",     "Vari-Mu Time",          0.f,  5.f,   1.f,  0.f,  K_CHOICE, "",    "1|2|3|4|5 Auto|6 Auto") \
    X(vmDrive,    "vmDrive",    "Vari-Mu Drive",         0.f,100.f,  30.f,  0.f,  K_FLOAT,  " %",  "") \
    X(vmOutput,   "vmOutput",   "Vari-Mu Output",      -12.f, 24.f,   0.f,  0.f,  K_FLOAT,  " dB", "") \
    X(ottDepth,   "ottDepth",   "OTT Depth",             0.f,100.f,  50.f,  0.f,  K_FLOAT,  " %",  "") \
    X(ottTime,    "ottTime",    "OTT Time",              0.f,100.f, 100.f,  0.f,  K_FLOAT,  " %",  "") \
    X(ottUp,      "ottUp",      "OTT Upward",            0.f,100.f, 100.f,  0.f,  K_FLOAT,  " %",  "") \
    X(ottDown,    "ottDown",    "OTT Downward",          0.f,100.f, 100.f,  0.f,  K_FLOAT,  " %",  "") \
    X(ottIn,      "ottIn",      "OTT Input",           -12.f, 12.f,   0.f,  0.f,  K_FLOAT,  " dB", "") \
    X(ottOut,     "ottOut",     "OTT Output",          -24.f, 12.f,   0.f,  0.f,  K_FLOAT,  " dB", "") \
    X(ottLow,     "ottLow",     "OTT Low Gain",        -12.f, 12.f,   6.f,  0.f,  K_FLOAT,  " dB", "") \
    X(ottMid,     "ottMid",     "OTT Mid Gain",        -12.f, 12.f,   4.f,  0.f,  K_FLOAT,  " dB", "") \
    X(ottHigh,    "ottHigh",    "OTT High Gain",       -12.f, 12.f,   6.f,  0.f,  K_FLOAT,  " dB", "") \
    X(ottX1,      "ottX1",      "OTT Low/Mid",          40.f,1000.f, 88.f,200.f,  K_FLOAT,  " Hz", "") \
    X(ottX2,      "ottX2",      "OTT Mid/High",        500.f,10000.f,2500.f,2500.f,K_FLOAT, " Hz", "") \
    X(dpPunch,    "dpPunch",    "Punch",                 0.f,100.f,  50.f,  0.f,  K_FLOAT,  " %",  "") \
    X(dpBody,     "dpBody",     "Body",               -100.f,100.f,   0.f,  0.f,  K_FLOAT,  " %",  "") \
    X(dpCrush,    "dpCrush",    "Crush",                 0.f,100.f,   0.f,  0.f,  K_FLOAT,  " %",  "")

#define CMP_PARAM_LIST(X) CMP_MAIN(X) CMP_BAND(X,1) CMP_BAND(X,2) CMP_BAND(X,3) CMP_BAND(X,4) \
                          CMP_BAND(X,5) CMP_BAND(X,6) CMP_BAND(X,7) CMP_BAND(X,8) CMP_WAVE2(X)

#define CMP_ENUM(E, id, nm, mn, mx, df, ct, kd, un, ch) E,
enum ParamIndex { CMP_PARAM_LIST(CMP_ENUM) kNumParams };
#undef CMP_ENUM

struct ParamDef
{
    const char* id; const char* name;
    float mn, mx, def, centre; int kind; const char* unit; const char* choices;
};

#define CMP_DEF(E, id, nm, mn, mx, df, ct, kd, un, ch) { id, nm, mn, mx, df, ct, kd, un, ch },
inline const ParamDef kParamDefs[kNumParams] = { CMP_PARAM_LIST(CMP_DEF) };
#undef CMP_DEF

// band parameter helpers (band 0..7)
inline constexpr int kBandStride = mb2Thr - mb1Thr;
inline constexpr int bandParam (int band, int which) { return mb1Thr + band * kBandStride + which; }
enum BandField { BF_Thr = 0, BF_Ratio, BF_Mode, BF_Att, BF_Rel, BF_Gain, BF_Range, BF_Solo, BF_Byp, BF_Sc };

inline std::vector<std::string> splitChoices (const char* s)
{
    std::vector<std::string> out; std::string cur;
    for (; *s; ++s) { if (*s == '|') { out.push_back (cur); cur.clear(); } else cur += *s; }
    if (! cur.empty()) out.push_back (cur);
    return out;
}

inline int indexOfId (const char* id)
{
    for (int i = 0; i < kNumParams; ++i) if (std::strcmp (kParamDefs[i].id, id) == 0) return i;
    return -1;
}

inline void fillDefaults (float* v) { for (int i = 0; i < kNumParams; ++i) v[i] = kParamDefs[i].def; }

enum Style { S_Clean = 0, S_Classic, S_Opto, S_Vocal, S_Mastering, S_Bus, S_Punch, S_Pumping };
enum Model { M_Style = 0, M_Fet, M_VariMu, M_Ott, M_DrumPunch };
inline int modelOf (const float* v) noexcept { const int m = (int) (v[cpModel] + 0.5f); return m < 0 ? 0 : (m > 4 ? 4 : m); }
} // namespace cmp
