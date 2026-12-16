// Parameter table shared by the processor, presets, assistant and tests. Pure C++.
#pragma once
#include <string>
#include <vector>

namespace mma
{
constexpr int kEqBands = 6;
constexpr int kMbBands = 4;

enum Mode { MODE_Master, MODE_Mix };
enum ResMode { RES_Stereo, RES_Mid, RES_Side, RES_MidSide };
enum Dither { DITHER_Off, DITHER_24, DITHER_16 };

enum Param
{
    // global and assistant
    P_INPUT, P_OUTPUT, P_MODE, P_GENRE, P_TARGET, P_AMOUNT,
    // resonance suppressor
    P_RES_ON, P_RES_DEPTH, P_RES_SHARP, P_RES_SELECT, P_RES_ATTACK, P_RES_RELEASE, P_RES_LO, P_RES_HI, P_RES_MODE, P_RES_DELTA, P_RES_MIX,
    // auto EQ
    P_AEQ_ON, P_AEQ_RECOVER, P_AEQ_TAME, P_AEQ_BIAS, P_AEQ_BRIGHTEN, P_AEQ_LO, P_AEQ_HI, P_AEQ_SPEED,
    // EQ: on, high-pass, low-pass, then freq/gain/q for six bands
    P_EQ_ON, P_EQ_HP, P_EQ_LP, P_EQ_BANDS,
    // multiband dynamics and imager
    P_MB_ON = P_EQ_BANDS + kEqBands * 3, P_IMG_ON, P_MB_X1, P_MB_X2, P_MB_X3, P_MB_ATTACK, P_MB_RELEASE, P_MB_MIX, P_MB_BANDS,
    // limiter
    P_LIM_ON = P_MB_BANDS + kMbBands * 4, P_LIM_GAIN, P_LIM_CEILING, P_LIM_RELEASE, P_LIM_STYLE, P_LIM_DITHER,
    kNumParams
};
enum EqBandParam { EQ_FREQ, EQ_GAIN, EQ_Q };
enum MbBandParam { MB_THRESH, MB_RATIO, MB_GAIN, MB_WIDTH };
inline constexpr int eqParam(int band, int p) { return P_EQ_BANDS + band * 3 + p; }
inline constexpr int mbParam(int band, int p) { return P_MB_BANDS + band * 4 + p; }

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

inline const std::vector<std::string>& genreNames()
{
    static const std::vector<std::string> n { "Neutral", "Pop", "Rock", "Hip-Hop", "Electronic", "Acoustic", "Ambient", "Lo-Fi", "Reference" };
    return n;
}
inline const std::vector<std::string>& limiterStyleNames()
{
    static const std::vector<std::string> n { "Transparent", "Punchy", "Dynamic", "Allround", "Aggressive", "Bus", "Safe", "Modern" };
    return n;
}

inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> defs = []
    {
        std::vector<ParamDef> d;
        d.push_back({ "input", "Input", ParamKind::Float, -24, 24, 0, 0, "dB", {} });
        d.push_back({ "output", "Output", ParamKind::Float, -24, 24, 0, 0, "dB", {} });
        d.push_back({ "mode", "Mode", ParamKind::Choice, 0, 1, MODE_Master, 0, "", { "Master", "Mix" } });
        d.push_back({ "genre", "Target", ParamKind::Choice, 0, (float) genreNames().size() - 1, 1, 0, "", genreNames() });
        d.push_back({ "target", "Target Loudness", ParamKind::Float, -20, -6, -14, 0, "LUFS", {} });
        d.push_back({ "amount", "Assist Amount", ParamKind::Float, 0, 100, 70, 0, "%", {} });

        d.push_back({ "res_on", "Resonance On", ParamKind::Bool, 0, 1, 0, 0, "", {} });
        d.push_back({ "res_depth", "Resonance Depth", ParamKind::Float, 0, 100, 40, 0, "%", {} });
        d.push_back({ "res_sharp", "Resonance Sharpness", ParamKind::Float, 0, 100, 50, 0, "%", {} });
        d.push_back({ "res_select", "Resonance Selectivity", ParamKind::Float, 0, 100, 50, 0, "%", {} });
        d.push_back({ "res_attack", "Resonance Attack", ParamKind::Float, 1, 200, 10, 20, "ms", {} });
        d.push_back({ "res_release", "Resonance Release", ParamKind::Float, 10, 1000, 120, 150, "ms", {} });
        d.push_back({ "res_lo", "Resonance Low", ParamKind::Float, 20, 2000, 200, 200, "Hz", {} });
        d.push_back({ "res_hi", "Resonance High", ParamKind::Float, 2000, 20000, 16000, 8000, "Hz", {} });
        d.push_back({ "res_mode", "Resonance Mode", ParamKind::Choice, 0, 3, RES_Stereo, 0, "", { "Stereo", "Mid", "Side", "Mid/Side" } });
        d.push_back({ "res_delta", "Resonance Delta", ParamKind::Bool, 0, 1, 0, 0, "", {} });
        d.push_back({ "res_mix", "Resonance Mix", ParamKind::Float, 0, 100, 100, 0, "%", {} });

        d.push_back({ "aeq_on", "Auto EQ On", ParamKind::Bool, 0, 1, 0, 0, "", {} });
        d.push_back({ "aeq_recover", "Auto EQ Recover", ParamKind::Float, 0, 100, 30, 0, "%", {} });
        d.push_back({ "aeq_tame", "Auto EQ Tame", ParamKind::Float, 0, 100, 30, 0, "%", {} });
        d.push_back({ "aeq_bias", "Auto EQ Bias", ParamKind::Float, -100, 100, 0, 0, "%", {} });
        d.push_back({ "aeq_brighten", "Auto EQ Brighten", ParamKind::Float, 0, 100, 0, 0, "%", {} });
        d.push_back({ "aeq_lo", "Auto EQ Low", ParamKind::Float, 20, 1000, 40, 120, "Hz", {} });
        d.push_back({ "aeq_hi", "Auto EQ High", ParamKind::Float, 2000, 20000, 16000, 8000, "Hz", {} });
        d.push_back({ "aeq_speed", "Auto EQ Speed", ParamKind::Float, 0.1f, 5, 1, 1, "s", {} });

        d.push_back({ "eq_on", "EQ On", ParamKind::Bool, 0, 1, 1, 0, "", {} });
        d.push_back({ "eq_hp", "High-pass", ParamKind::Float, 10, 400, 10, 60, "Hz", {} });
        d.push_back({ "eq_lp", "Low-pass", ParamKind::Float, 2000, 22000, 22000, 9000, "Hz", {} });
        static const float eqFreq[kEqBands] = { 90, 220, 600, 1800, 4500, 10000 };
        static const char* eqName[kEqBands] = { "Low Shelf", "Low Mid", "Mid", "Upper Mid", "Presence", "High Shelf" };
        for (int b = 0; b < kEqBands; ++b)
        {
            const std::string p = "eq" + std::to_string(b + 1) + "_";
            const std::string n = std::string(eqName[b]) + " ";
            d.push_back({ p + "freq", n + "Freq", ParamKind::Float, 20, 20000, eqFreq[b], 1000, "Hz", {} });
            d.push_back({ p + "gain", n + "Gain", ParamKind::Float, -12, 12, 0, 0, "dB", {} });
            d.push_back({ p + "q", n + "Q", ParamKind::Float, 0.3f, 6, (b == 0 || b == kEqBands - 1) ? 0.7f : 0.9f, 1.2f, "", {} });
        }

        d.push_back({ "mb_on", "Multiband On", ParamKind::Bool, 0, 1, 0, 0, "", {} });
        d.push_back({ "img_on", "Imager On", ParamKind::Bool, 0, 1, 0, 0, "", {} });
        d.push_back({ "mb_x1", "Crossover 1", ParamKind::Float, 40, 600, 120, 150, "Hz", {} });
        d.push_back({ "mb_x2", "Crossover 2", ParamKind::Float, 300, 4000, 1000, 1200, "Hz", {} });
        d.push_back({ "mb_x3", "Crossover 3", ParamKind::Float, 2000, 16000, 6000, 6000, "Hz", {} });
        d.push_back({ "mb_attack", "Multiband Attack", ParamKind::Float, 0.5f, 100, 15, 15, "ms", {} });
        d.push_back({ "mb_release", "Multiband Release", ParamKind::Float, 10, 1000, 150, 150, "ms", {} });
        d.push_back({ "mb_mix", "Multiband Mix", ParamKind::Float, 0, 100, 100, 0, "%", {} });
        static const char* mbName[kMbBands] = { "Low", "Low Mid", "High Mid", "High" };
        for (int b = 0; b < kMbBands; ++b)
        {
            const std::string p = "mb" + std::to_string(b + 1) + "_";
            const std::string n = std::string(mbName[b]) + " ";
            d.push_back({ p + "thresh", n + "Threshold", ParamKind::Float, -60, 0, -18, 0, "dB", {} });
            d.push_back({ p + "ratio", n + "Ratio", ParamKind::Float, 1, 10, 2, 3, ":1", {} });
            d.push_back({ p + "gain", n + "Gain", ParamKind::Float, -12, 12, 0, 0, "dB", {} });
            d.push_back({ p + "width", n + "Width", ParamKind::Float, 0, 200, 100, 0, "%", {} });
        }

        d.push_back({ "lim_on", "Limiter On", ParamKind::Bool, 0, 1, 1, 0, "", {} });
        d.push_back({ "lim_gain", "Limiter Gain", ParamKind::Float, 0, 24, 0, 0, "dB", {} });
        d.push_back({ "lim_ceiling", "Ceiling", ParamKind::Float, -6, 0, -1, 0, "dBTP", {} });
        d.push_back({ "lim_release", "Limiter Release", ParamKind::Float, 5, 1000, 150, 150, "ms", {} });
        d.push_back({ "lim_style", "Limiter Style", ParamKind::Choice, 0, 7, 0, 0, "", limiterStyleNames() });
        d.push_back({ "lim_dither", "Dither", ParamKind::Choice, 0, 2, DITHER_Off, 0, "", { "Off", "24-bit", "16-bit" } });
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
} // namespace mma
