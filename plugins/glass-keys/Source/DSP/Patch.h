// Glass Keys - parameter model shared by the DSP engine, presets, tests and the JUCE wrapper.
// No JUCE includes here so the engine can be unit-tested stand-alone.
#pragma once
#include <algorithm>
#include <array>
#include <cstdio>
#include <cmath>
#include <string>
#include <vector>

namespace gk
{
// ---- Global parameters. The first eight map to Live's first Configure / Push slots. ----
enum Gp
{
    Bright = 0, Glass, Decay, Algo, Feedback, FltCut, RevMix, Master,
    Click, Mono, Glide, BendRange, Spread,
    LfoRate, LfoShape, LfoFade, LfoPitch, LfoFm, LfoFilt, LfoAmp,
    FltType, FltRes, FltEnv, FltKey, FltVel, FltA, FltD, FltS, FltR,
    ChorusMix, ChorusRate, ChorusDepth, DelayMix, DelayTime, DelayFb, RevSize, RevDamp, PEnvAmt, PEnvTime,
    NumGlobal
};

// ---- Per-operator parameters (4 operators A..D) ----
enum OpP { OLevel = 0, OCoarse, OFine, OFixed, OFixedHz, OWave, OVel, OKey, OAm, OA, OD, OS, OR_, NumOpParams };

constexpr int kNumOps = 4;
constexpr int kNumParams = NumGlobal + kNumOps * NumOpParams;
constexpr int opIdx (int op, int p) { return NumGlobal + op * NumOpParams + p; }

constexpr int kNumRatios = 20;
inline const float* ratioTable()
{
    static const float t[kNumRatios] = { 0.25f, 0.5f, 0.75f, 1.f, 1.5f, 2.f, 2.5f, 3.f, 3.5f, 4.f,
                                         5.f, 6.f, 7.f, 8.f, 9.f, 10.f, 11.f, 12.f, 14.f, 16.f };
    return t;
}

struct ParamSpec
{
    enum Kind { Float, Choice, Bool };
    std::string id, name, suffix;
    Kind kind = Float;
    float lo = 0, hi = 1, def = 0;
    float centre = 0;                 // > 0: skew so this value sits mid-slider
    std::vector<std::string> choices; // for Choice
};

inline const std::vector<std::string>& waveNames()
{
    static const std::vector<std::string> n { "Sine", "Half", "Abs", "Pulse", "Even", "Triangle", "Saw", "Square" };
    return n;
}

struct AlgoDef { unsigned char mod[4]; unsigned char carrier; const char* name; };
// mod[i] bit j: operator j modulates operator i. Modulators always have a higher index (A is the main carrier).
inline const AlgoDef* algos()
{
    static const AlgoDef a[11] = {
        { { 0x2, 0x4, 0x8, 0x0 }, 0x1, "Stack" },
        { { 0x2, 0xC, 0x0, 0x0 }, 0x1, "Twin Mod" },
        { { 0xA, 0x4, 0x8, 0x0 }, 0x1, "Bypass" },
        { { 0x6, 0x8, 0x8, 0x0 }, 0x1, "Fork" },
        { { 0xE, 0x0, 0x0, 0x0 }, 0x1, "Triple" },
        { { 0x2, 0x0, 0x8, 0x0 }, 0x5, "Duo" },
        { { 0x2, 0x0, 0x0, 0x0 }, 0xD, "Pair+2" },
        { { 0x2, 0x4, 0x0, 0x0 }, 0x9, "Chain+1" },
        { { 0x8, 0x8, 0x8, 0x0 }, 0x7, "Fan" },
        { { 0x0, 0x0, 0x0, 0x0 }, 0xF, "Organ" },
        { { 0x2, 0x4, 0x8, 0x0 }, 0xF, "Cascade" } };
    return a;
}
constexpr int kNumAlgos = 11;

inline const std::vector<ParamSpec>& specs()
{
    static const std::vector<ParamSpec> s = []
    {
        std::vector<ParamSpec> v (kNumParams);
        auto F = [&] (int i, const char* id, const char* name, float lo, float hi, float def, const char* suf = "", float centre = 0.f)
        { auto& p = v[(size_t) i]; p.id = id; p.name = name; p.kind = ParamSpec::Float; p.lo = lo; p.hi = hi; p.def = def; p.suffix = suf; p.centre = centre; };
        auto C = [&] (int i, const char* id, const char* name, std::vector<std::string> ch, int def)
        { auto& p = v[(size_t) i]; p.id = id; p.name = name; p.kind = ParamSpec::Choice; p.lo = 0; p.hi = (float) ch.size() - 1; p.def = (float) def; p.choices = std::move (ch); };
        auto B = [&] (int i, const char* id, const char* name, bool def)
        { auto& p = v[(size_t) i]; p.id = id; p.name = name; p.kind = ParamSpec::Bool; p.lo = 0; p.hi = 1; p.def = def ? 1.f : 0.f; };

        F (Bright, "bright", "Brightness", 0, 1, 0.5f);
        F (Glass, "glass", "Glass", 0, 1, 0.f);
        F (Decay, "decay", "Decay", 0, 1, 0.5f);
        { std::vector<std::string> n; for (int i = 0; i < kNumAlgos; ++i) n.push_back (std::to_string (i + 1) + " " + algos()[i].name); C (Algo, "algo", "Algorithm", n, 5); }
        F (Feedback, "feedback", "Feedback", 0, 1, 0.f);
        F (FltCut, "flt_cut", "Cutoff", 20, 20000, 20000, " Hz", 1500.f);
        F (RevMix, "rev_mix", "Reverb Mix", 0, 1, 0.f);
        F (Master, "master", "Master", -36, 6, -6, " dB");
        F (Click, "click", "Click", 0, 1, 0.f);
        B (Mono, "mono", "Mono", false);
        F (Glide, "glide", "Glide", 0, 2, 0.f, " s", 0.25f);
        F (BendRange, "bend", "Bend Range", 0, 24, 2, " st");
        F (Spread, "spread", "Key Spread", 0, 1, 0.3f);
        F (LfoRate, "lfo_rate", "LFO Rate", 0.05f, 20, 5, " Hz", 3.f);
        C (LfoShape, "lfo_shape", "LFO Shape", { "Sine", "Triangle", "Ramp", "Square", "Sample&Hold" }, 0);
        F (LfoFade, "lfo_fade", "LFO Fade", 0, 5, 0, " s", 0.5f);
        F (LfoPitch, "lfo_pitch", "LFO Pitch", 0, 2, 0, " st");
        F (LfoFm, "lfo_fm", "LFO FM", 0, 1, 0);
        F (LfoFilt, "lfo_filter", "LFO Filter", 0, 1, 0);
        F (LfoAmp, "lfo_amp", "LFO Amp", 0, 1, 0);
        C (FltType, "flt_type", "Filter", { "Off", "LP 12", "LP 24", "HP 12", "BP 12" }, 0);
        F (FltRes, "flt_res", "Resonance", 0, 1, 0.1f);
        F (FltEnv, "flt_env", "Filter Env", -1, 1, 0);
        F (FltKey, "flt_key", "Key Track", 0, 1, 0.3f);
        F (FltVel, "flt_vel", "Filter Vel", 0, 1, 0);
        F (FltA, "flt_a", "Filter A", 0.001f, 8, 0.005f, " s", 0.5f);
        F (FltD, "flt_d", "Filter D", 0.005f, 8, 0.6f, " s", 0.7f);
        F (FltS, "flt_s", "Filter S", 0, 1, 0.f);
        F (FltR, "flt_r", "Filter R", 0.01f, 8, 0.3f, " s", 0.7f);
        F (ChorusMix, "chorus_mix", "Chorus Mix", 0, 1, 0);
        F (ChorusRate, "chorus_rate", "Chorus Rate", 0.05f, 5, 0.6f, " Hz", 0.8f);
        F (ChorusDepth, "chorus_depth", "Chorus Depth", 0, 1, 0.5f);
        F (DelayMix, "delay_mix", "Delay Mix", 0, 1, 0);
        F (DelayTime, "delay_time", "Delay Time", 0.02f, 1.0f, 0.33f, " s", 0.3f);
        F (DelayFb, "delay_fb", "Delay Feedback", 0, 0.9f, 0.35f);
        F (RevSize, "rev_size", "Reverb Size", 0, 1, 0.6f);
        F (RevDamp, "rev_damp", "Reverb Damp", 0, 1, 0.5f);
        F (PEnvAmt, "penv_amt", "Pitch Env", -24, 24, 0, " st");
        F (PEnvTime, "penv_time", "Pitch Env Time", 0.005f, 4, 0.12f, " s", 0.3f);

        for (int o = 0; o < kNumOps; ++o)
        {
            const std::string pre = "op" + std::to_string (o + 1) + "_";
            const std::string nm = std::string ("Op ") + (char) ('A' + o) + " ";
            auto id = [&] (const char* x) { return pre + x; };
            auto name = [&] (const char* x) { return nm + x; };
            std::string sid[NumOpParams], snm[NumOpParams];
            const char* ids[NumOpParams] = { "level", "coarse", "fine", "fixed", "fixed_hz", "wave", "vel", "key", "am", "a", "d", "s", "r" };
            const char* nms[NumOpParams] = { "Level", "Ratio", "Fine", "Fixed", "Fixed Hz", "Wave", "Velocity", "Key Scale", "LFO AM", "Attack", "Decay", "Sustain", "Release" };
            for (int p = 0; p < NumOpParams; ++p) { sid[p] = id (ids[p]); snm[p] = name (nms[p]); }
            const float lvl[4] = { 1.f, 0.55f, 0.f, 0.f };
            const int rat[4] = { 3, 5, 3, 3 };
            F (opIdx (o, OLevel), sid[OLevel].c_str(), snm[OLevel].c_str(), 0, 1, lvl[o]);
            { std::vector<std::string> n; for (int i = 0; i < kNumRatios; ++i) { char b[16]; std::snprintf (b, sizeof b, "%g", (double) ratioTable()[i]); n.push_back (b); }
              C (opIdx (o, OCoarse), sid[OCoarse].c_str(), snm[OCoarse].c_str(), n, rat[o]); }
            F (opIdx (o, OFine), sid[OFine].c_str(), snm[OFine].c_str(), -1, 1, 0);
            B (opIdx (o, OFixed), sid[OFixed].c_str(), snm[OFixed].c_str(), false);
            F (opIdx (o, OFixedHz), sid[OFixedHz].c_str(), snm[OFixedHz].c_str(), 1, 8000, 440, " Hz", 440.f);
            C (opIdx (o, OWave), sid[OWave].c_str(), snm[OWave].c_str(), waveNames(), 0);
            F (opIdx (o, OVel), sid[OVel].c_str(), snm[OVel].c_str(), 0, 1, 0.5f);
            F (opIdx (o, OKey), sid[OKey].c_str(), snm[OKey].c_str(), -1, 1, 0);
            F (opIdx (o, OAm), sid[OAm].c_str(), snm[OAm].c_str(), 0, 1, 0);
            F (opIdx (o, OA), sid[OA].c_str(), snm[OA].c_str(), 0.001f, 10, 0.002f, " s", 0.4f);
            F (opIdx (o, OD), sid[OD].c_str(), snm[OD].c_str(), 0.005f, 10, o == 0 ? 1.8f : 0.7f, " s", 0.8f);
            F (opIdx (o, OS), sid[OS].c_str(), snm[OS].c_str(), 0, 1, 0);
            F (opIdx (o, OR_), sid[OR_].c_str(), snm[OR_].c_str(), 0.01f, 10, 0.35f, " s", 0.8f);
        }
        return v;
    }();
    return s;
}

struct Patch
{
    std::array<float, kNumParams> v {};

    Patch() { for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = specs()[(size_t) i].def; }

    float& g (int i) { return v[(size_t) i]; }
    float g (int i) const { return v[(size_t) i]; }
    float& op (int o, int p) { return v[(size_t) opIdx (o, p)]; }
    float op (int o, int p) const { return v[(size_t) opIdx (o, p)]; }

    float ratio (int o) const
    {
        const int idx = std::max (0, std::min (kNumRatios - 1, (int) std::lround (op (o, OCoarse))));
        return std::max (0.05f, ratioTable()[idx] + op (o, OFine));
    }
};
} // namespace gk
