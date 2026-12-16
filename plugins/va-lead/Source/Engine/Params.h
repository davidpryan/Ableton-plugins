// Parameter model shared by the engine, the plug-in wrapper, presets and tests. JUCE-free.
#pragma once
#include <string>
#include <vector>

namespace va
{
enum Kind { kFloat = 0, kChoice = 1, kToggle = 2, kInt = 3 };

struct ParamDef
{
    std::string id, name, group;
    float lo = 0, hi = 1, def = 0;
    int kind = kFloat;
    float skew = 1.0f; // JUCE style skew (<1 = more resolution at the low end)
    std::vector<std::string> choices;
    std::string unit;
};

// ---- layout (indices into the flat parameter array) ----
enum Global { G_GAIN, G_VOICES, G_MODE, G_PORTA, G_PORTAMODE, G_BEND, G_TUNE, G_FILTROUTE, G_DRIFT, G_COUNT };
constexpr int kGlobalBase = 0;

enum PartP { PT_VOL, PT_PAN, PT_XMODE, PT_XAMT, PT_STRIDE = 4 };
constexpr int kPartBase = 16; // 2 parts

enum OscP { O_WAVE, O_OCT, O_SEMI, O_FINE, O_PHASE, O_RETRIG, O_PW, O_UNI, O_DETUNE, O_SPREAD, O_LEVEL, O_PAN, O_STRIDE = 12 };
constexpr int kOscBase = 32; // 4 oscillators: A1 A2 B1 B2

enum FiltP { F_TYPE, F_CUT, F_RES, F_DRIVE, F_KEY, F_ENV, F_VEL, F_STRIDE = 8 };
constexpr int kFiltBase = 96; // 2 filters

enum EnvP { E_A, E_D, E_S, E_R, E_VEL, E_STRIDE = 6 };
constexpr int kEnvBase = 120; // 0 = amp, 1..3 = mod envelopes

enum LfoP { L_SHAPE, L_RATE, L_SYNC, L_PHASE, L_RETRIG, L_FADE, L_STRIDE = 8 };
constexpr int kLfoBase = 144; // 3 LFOs

enum ModP { M_SRC, M_DST, M_AMT, M_VIA, M_STRIDE = 4 };
constexpr int kModBase = 168; // 12 slots
constexpr int kNumModSlots = 12;

enum ArpP { A_ON, A_MODE, A_OCT, A_RATE, A_GATE, A_SWING, A_HOLD, A_STEPS, A_HUMAN, A_COUNT };
constexpr int kArpBase = 216;
enum Lane { LN_ON, LN_TRANS, LN_VEL, LN_GATE, LN_COUNT };
constexpr int kLaneBase = 232; // lane * 16 + step
constexpr int kNumSteps = 16;

enum FxP
{
    X_DIST_ON = 300, X_DIST_TYPE, X_DIST_DRIVE, X_DIST_TONE, X_DIST_MIX,
    X_PH_ON = 306, X_PH_RATE, X_PH_DEPTH, X_PH_FB, X_PH_STAGES, X_PH_MIX,
    X_CH_ON = 313, X_CH_MODE, X_CH_RATE, X_CH_DEPTH, X_CH_DELAY, X_CH_MIX,
    X_EQ_ON = 320, X_EQ_LOW, X_EQ_MIDF, X_EQ_MID, X_EQ_HIGH,
    X_DL_ON = 326, X_DL_SYNCL, X_DL_SYNCR, X_DL_TIMEL, X_DL_TIMER, X_DL_FB, X_DL_PING, X_DL_LP, X_DL_MIX,
    X_RV_ON = 335, X_RV_SIZE, X_RV_DAMP, X_RV_WIDTH, X_RV_PRE, X_RV_MIX,
    X_CP_ON = 341, X_CP_THR, X_CP_RATIO, X_CP_ATT, X_CP_REL, X_CP_MAKEUP,
    kNumParams = 352
};

constexpr int kNumOsc = 4;
constexpr int kNumFilt = 2;
constexpr int kNumEnv = 4;
constexpr int kNumLfo = 3;

inline int oscP(int osc, int p) { return kOscBase + osc * O_STRIDE + p; }
inline int partP(int part, int p) { return kPartBase + part * PT_STRIDE + p; }
inline int filtP(int f, int p) { return kFiltBase + f * F_STRIDE + p; }
inline int envP(int e, int p) { return kEnvBase + e * E_STRIDE + p; }
inline int lfoP(int l, int p) { return kLfoBase + l * L_STRIDE + p; }
inline int modP(int s, int p) { return kModBase + s * M_STRIDE + p; }
inline int laneP(int lane, int step) { return kLaneBase + lane * kNumSteps + step; }

enum Wave { W_SINE, W_TRI, W_SAW, W_PULSE, W_NOISE, W_COUNT };
enum Retrig { R_FREE, R_RETRIG, R_RANDOM };
enum XMode { X_OFF, X_FM, X_RING, X_SYNC, X_AM };
enum FType { FT_LP12, FT_LP24, FT_BP12, FT_BP24, FT_HP12, FT_HP24, FT_NOTCH, FT_LADDER, FT_COMB, FT_VOWEL };
enum Route { RT_SPLIT, RT_SERIAL, RT_DUAL, RT_F1ONLY };
enum VMode { VM_POLY, VM_MONO, VM_LEGATO };
enum LfoShape { LS_SINE, LS_TRI, LS_SAWUP, LS_SAWDN, LS_SQUARE, LS_SH, LS_SMOOTH };
enum ModSrc { MS_OFF, MS_LFO1, MS_LFO2, MS_LFO3, MS_ENV1, MS_ENV2, MS_ENV3, MS_VEL, MS_KEY, MS_MODWHEEL, MS_AFTER, MS_BEND, MS_RANDOM, MS_CONST, MS_COUNT };
enum ModDst
{
    MD_OFF, MD_PITCH, MD_PITCH_A, MD_PITCH_B, MD_CUT1, MD_CUT2, MD_CUT12, MD_RES1, MD_RES2, MD_PW, MD_LEVEL_A, MD_LEVEL_B,
    MD_AMP, MD_PAN, MD_DETUNE, MD_XMOD_A, MD_XMOD_B, MD_DRIVE1, MD_DRIVE2, MD_LFO1RATE, MD_LFO2RATE, MD_LFO3RATE, MD_COUNT
};
enum ArpMode { AM_UP, AM_DOWN, AM_UPDOWN, AM_DOWNUP, AM_RANDOM, AM_ASPLAYED, AM_CHORD, AM_CONVERGE };

const std::vector<ParamDef>& paramDefs();           // size kNumParams, built once
int paramIndex(const std::string& id);              // -1 if unknown
const std::vector<std::string>& syncNames();        // "Free", "1/1", ...
float syncBeats(int syncIndex);                     // beats per cycle (0 for Free)
std::vector<float> defaultValues();
std::string formatValue(int index, float v);        // human-readable (for UI / host)
} // namespace va
