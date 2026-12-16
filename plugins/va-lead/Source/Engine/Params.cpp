#include "Params.h"
#include <cmath>
#include <cstdio>
#include <map>

namespace va
{
static const std::vector<std::string> kSync = { "Free", "1/1", "1/2", "1/2.", "1/4", "1/4T", "1/4.", "1/8", "1/8T", "1/8.", "1/16", "1/16T", "1/16.", "1/32" };
static const float kSyncBeatsTbl[] = { 0.f, 4.f, 2.f, 3.f, 1.f, 2.f / 3.f, 1.5f, 0.5f, 1.f / 3.f, 0.75f, 0.25f, 1.f / 6.f, 0.375f, 0.125f };

const std::vector<std::string>& syncNames() { return kSync; }
float syncBeats(int i) { return (i < 0 || i >= (int) kSync.size()) ? 0.f : kSyncBeatsTbl[i]; }

namespace
{
struct Builder
{
    std::vector<ParamDef> defs;
    Builder() { defs.resize(kNumParams); for (int i = 0; i < kNumParams; ++i) { defs[(size_t) i].id = "unused" + std::to_string(i); defs[(size_t) i].name = "-"; defs[(size_t) i].group = "-"; } }

    ParamDef& set(int idx, const std::string& id, const std::string& name, const std::string& group, float lo, float hi, float def, float skew = 1.f, const std::string& unit = {})
    {
        auto& d = defs[(size_t) idx];
        d.id = id; d.name = name; d.group = group; d.lo = lo; d.hi = hi; d.def = def; d.kind = kFloat; d.skew = skew; d.unit = unit;
        return d;
    }
    void choice(int idx, const std::string& id, const std::string& name, const std::string& group, std::vector<std::string> c, int def)
    {
        auto& d = set(idx, id, name, group, 0, (float) c.size() - 1, (float) def);
        d.kind = kChoice; d.choices = std::move(c);
    }
    void toggle(int idx, const std::string& id, const std::string& name, const std::string& group, bool def)
    {
        auto& d = set(idx, id, name, group, 0, 1, def ? 1.f : 0.f);
        d.kind = kToggle;
    }
    void integer(int idx, const std::string& id, const std::string& name, const std::string& group, int lo, int hi, int def, const std::string& unit = {})
    {
        auto& d = set(idx, id, name, group, (float) lo, (float) hi, (float) def, 1.f, unit);
        d.kind = kInt;
    }
};

std::vector<ParamDef> build()
{
    Builder b;
    const std::vector<std::string> waves = { "Sine", "Triangle", "Saw", "Pulse", "Noise" };
    const std::vector<std::string> retrig = { "Free", "Retrig", "Random" };
    const std::vector<std::string> xmodes = { "Off", "FM", "Ring", "Sync", "AM" };
    const std::vector<std::string> ftypes = { "LP12", "LP24", "BP12", "BP24", "HP12", "HP24", "Notch", "Ladder", "Comb", "Vowel" };
    const std::vector<std::string> lfoShapes = { "Sine", "Triangle", "Saw Up", "Saw Down", "Square", "Sample&Hold", "Smooth Random" };

    // global
    b.set(G_GAIN, "gain", "Master", "Global", 0.f, 1.f, 0.7f);
    b.integer(G_VOICES, "voices", "Voices", "Global", 1, 16, 8);
    b.choice(G_MODE, "mode", "Voice Mode", "Global", { "Poly", "Mono", "Legato" }, 0);
    b.set(G_PORTA, "porta", "Portamento", "Global", 0.f, 2000.f, 0.f, 0.4f, "ms");
    b.choice(G_PORTAMODE, "portamode", "Porta Mode", "Global", { "Always", "Legato" }, 0);
    b.integer(G_BEND, "bend", "Bend Range", "Global", 0, 24, 2, "st");
    b.set(G_TUNE, "tune", "Master Tune", "Global", -100.f, 100.f, 0.f, 1.f, "ct");
    b.choice(G_FILTROUTE, "filtroute", "Filter Routing", "Filter", { "Split A>F1 B>F2", "Serial F1>F2", "Dual", "F1 Only" }, 0);
    b.set(G_DRIFT, "drift", "Analog Drift", "Global", 0.f, 1.f, 0.1f);

    // parts
    const char* partNames[2] = { "A", "B" };
    for (int p = 0; p < 2; ++p)
    {
        std::string pid = p == 0 ? "pa" : "pb", pn = std::string("Part ") + partNames[p];
        b.set(partP(p, PT_VOL), pid + "_vol", pn + " Volume", pn, 0.f, 1.f, p == 0 ? 1.f : 0.f);
        b.set(partP(p, PT_PAN), pid + "_pan", pn + " Pan", pn, -1.f, 1.f, 0.f);
        b.choice(partP(p, PT_XMODE), pid + "_xmode", pn + " Cross Mod", pn, xmodes, 0);
        b.set(partP(p, PT_XAMT), pid + "_xamt", pn + " Cross Amount", pn, 0.f, 1.f, 0.f);
    }

    // oscillators
    const char* oid[4] = { "a1", "a2", "b1", "b2" };
    const char* onm[4] = { "A1", "A2", "B1", "B2" };
    for (int o = 0; o < 4; ++o)
    {
        std::string id = oid[o], nm = std::string("Osc ") + onm[o], g = nm;
        b.choice(oscP(o, O_WAVE), id + "_wave", nm + " Wave", g, waves, W_SAW);
        b.integer(oscP(o, O_OCT), id + "_oct", nm + " Octave", g, -3, 3, 0, "oct");
        b.integer(oscP(o, O_SEMI), id + "_semi", nm + " Semi", g, -12, 12, 0, "st");
        b.set(oscP(o, O_FINE), id + "_fine", nm + " Fine", g, -100.f, 100.f, 0.f, 1.f, "ct");
        b.set(oscP(o, O_PHASE), id + "_phase", nm + " Phase", g, 0.f, 360.f, 0.f, 1.f, "deg");
        b.choice(oscP(o, O_RETRIG), id + "_retrig", nm + " Retrig", g, retrig, R_RANDOM);
        b.set(oscP(o, O_PW), id + "_pw", nm + " Pulse Width", g, 0.02f, 0.98f, 0.5f);
        b.integer(oscP(o, O_UNI), id + "_uni", nm + " Unison", g, 1, 8, 1);
        b.set(oscP(o, O_DETUNE), id + "_det", nm + " Detune", g, 0.f, 1.f, 0.25f, 0.6f);
        b.set(oscP(o, O_SPREAD), id + "_spread", nm + " Stereo", g, 0.f, 1.f, 0.7f);
        b.set(oscP(o, O_LEVEL), id + "_lvl", nm + " Level", g, 0.f, 1.f, o == 0 ? 0.8f : 0.f);
        b.set(oscP(o, O_PAN), id + "_pan", nm + " Pan", g, -1.f, 1.f, 0.f);
    }

    // filters
    for (int f = 0; f < 2; ++f)
    {
        std::string id = f == 0 ? "f1" : "f2", nm = f == 0 ? "Filter 1" : "Filter 2";
        b.choice(filtP(f, F_TYPE), id + "_type", nm + " Type", nm, ftypes, f == 0 ? FT_LP24 : FT_LP12);
        b.set(filtP(f, F_CUT), id + "_cut", nm + " Cutoff", nm, 20.f, 20000.f, f == 0 ? 18000.f : 20000.f, 0.25f, "Hz");
        b.set(filtP(f, F_RES), id + "_res", nm + " Resonance", nm, 0.f, 1.f, 0.1f);
        b.set(filtP(f, F_DRIVE), id + "_drive", nm + " Drive", nm, 0.f, 1.f, 0.f);
        b.set(filtP(f, F_KEY), id + "_key", nm + " Key Track", nm, 0.f, 1.f, 0.f);
        b.set(filtP(f, F_ENV), id + "_env", nm + " Env Amount", nm, -1.f, 1.f, 0.f);
        b.set(filtP(f, F_VEL), id + "_vel", nm + " Velocity", nm, 0.f, 1.f, 0.f);
    }

    // envelopes
    const char* eid[4] = { "amp", "m1", "m2", "m3" };
    const char* enm[4] = { "Amp Env", "Mod Env 1", "Mod Env 2", "Mod Env 3" };
    for (int e = 0; e < 4; ++e)
    {
        std::string id = eid[e], nm = enm[e];
        b.set(envP(e, E_A), id + "_a", nm + " Attack", nm, 0.f, 10000.f, 2.f, 0.3f, "ms");
        b.set(envP(e, E_D), id + "_d", nm + " Decay", nm, 1.f, 10000.f, e == 0 ? 400.f : 300.f, 0.3f, "ms");
        b.set(envP(e, E_S), id + "_s", nm + " Sustain", nm, 0.f, 1.f, e == 0 ? 0.8f : 0.5f);
        b.set(envP(e, E_R), id + "_r", nm + " Release", nm, 1.f, 15000.f, e == 0 ? 200.f : 300.f, 0.3f, "ms");
        if (e == 0) b.set(envP(e, E_VEL), "amp_vel", "Amp Velocity", nm, 0.f, 1.f, 0.5f);
    }

    // LFOs
    for (int l = 0; l < 3; ++l)
    {
        std::string id = "l" + std::to_string(l + 1), nm = "LFO " + std::to_string(l + 1);
        b.choice(lfoP(l, L_SHAPE), id + "_shape", nm + " Shape", nm, lfoShapes, LS_SINE);
        b.set(lfoP(l, L_RATE), id + "_rate", nm + " Rate", nm, 0.02f, 40.f, 3.f, 0.35f, "Hz");
        b.choice(lfoP(l, L_SYNC), id + "_sync", nm + " Sync", nm, kSync, 0);
        b.set(lfoP(l, L_PHASE), id + "_phase", nm + " Phase", nm, 0.f, 360.f, 0.f, 1.f, "deg");
        b.toggle(lfoP(l, L_RETRIG), id + "_retrig", nm + " Key Retrig", nm, false);
        b.set(lfoP(l, L_FADE), id + "_fade", nm + " Fade In", nm, 0.f, 5000.f, 0.f, 0.4f, "ms");
    }

    // mod matrix
    std::vector<std::string> srcs = { "Off", "LFO 1", "LFO 2", "LFO 3", "Mod Env 1", "Mod Env 2", "Mod Env 3", "Velocity", "Key", "Mod Wheel", "Aftertouch", "Pitch Bend", "Random", "Constant" };
    std::vector<std::string> dsts = { "Off", "Pitch", "Pitch A", "Pitch B", "Cutoff 1", "Cutoff 2", "Cutoff 1+2", "Reso 1", "Reso 2", "Pulse Width", "Level A", "Level B", "Amp", "Pan", "Unison Detune", "XMod A", "XMod B", "Drive 1", "Drive 2", "LFO1 Rate", "LFO2 Rate", "LFO3 Rate" };
    std::vector<std::string> vias = srcs;
    for (int s = 0; s < kNumModSlots; ++s)
    {
        std::string id = "mm" + std::to_string(s + 1), nm = "Mod " + std::to_string(s + 1);
        b.choice(modP(s, M_SRC), id + "_src", nm + " Source", "Mod Matrix", srcs, 0);
        b.choice(modP(s, M_DST), id + "_dst", nm + " Dest", "Mod Matrix", dsts, 0);
        b.set(modP(s, M_AMT), id + "_amt", nm + " Amount", "Mod Matrix", -1.f, 1.f, 0.f);
        b.choice(modP(s, M_VIA), id + "_via", nm + " Via", "Mod Matrix", vias, 0);
    }

    // arp
    b.toggle(kArpBase + A_ON, "arp_on", "Arp On", "Arp", false);
    b.choice(kArpBase + A_MODE, "arp_mode", "Arp Mode", "Arp", { "Up", "Down", "Up/Down", "Down/Up", "Random", "As Played", "Chord", "Converge" }, 0);
    b.integer(kArpBase + A_OCT, "arp_oct", "Arp Octaves", "Arp", 1, 4, 1, "oct");
    b.choice(kArpBase + A_RATE, "arp_rate", "Arp Rate", "Arp", { "1/4", "1/4T", "1/8", "1/8.", "1/8T", "1/16", "1/16.", "1/16T", "1/32", "1/32T" }, 5);
    b.set(kArpBase + A_GATE, "arp_gate", "Arp Gate", "Arp", 0.05f, 1.f, 0.6f);
    b.set(kArpBase + A_SWING, "arp_swing", "Arp Swing", "Arp", 0.f, 0.75f, 0.f);
    b.toggle(kArpBase + A_HOLD, "arp_hold", "Arp Hold", "Arp", false);
    b.integer(kArpBase + A_STEPS, "arp_steps", "Pattern Steps", "Arp", 1, 16, 16);
    b.set(kArpBase + A_HUMAN, "arp_hum", "Arp Humanize", "Arp", 0.f, 1.f, 0.f);
    for (int s = 0; s < kNumSteps; ++s)
    {
        std::string n = std::to_string(s + 1), g = "Pattern";
        b.toggle(laneP(LN_ON, s), "st" + n + "_on", "Step " + n + " On", g, true);
        b.integer(laneP(LN_TRANS, s), "st" + n + "_tr", "Step " + n + " Transpose", g, -12, 12, 0, "st");
        b.set(laneP(LN_VEL, s), "st" + n + "_vel", "Step " + n + " Velocity", g, 0.f, 1.f, 0.8f);
        b.set(laneP(LN_GATE, s), "st" + n + "_gate", "Step " + n + " Gate", g, 0.1f, 2.f, 1.f);
    }

    // FX
    b.toggle(X_DIST_ON, "dist_on", "Distortion On", "Distortion", false);
    b.choice(X_DIST_TYPE, "dist_type", "Distortion Type", "Distortion", { "Soft", "Hard", "Fold", "Crush", "Tube" }, 0);
    b.set(X_DIST_DRIVE, "dist_drive", "Distortion Drive", "Distortion", 0.f, 1.f, 0.3f);
    b.set(X_DIST_TONE, "dist_tone", "Distortion Tone", "Distortion", 0.f, 1.f, 0.6f);
    b.set(X_DIST_MIX, "dist_mix", "Distortion Mix", "Distortion", 0.f, 1.f, 0.5f);

    b.toggle(X_PH_ON, "ph_on", "Phaser On", "Phaser", false);
    b.set(X_PH_RATE, "ph_rate", "Phaser Rate", "Phaser", 0.02f, 8.f, 0.4f, 0.4f, "Hz");
    b.set(X_PH_DEPTH, "ph_depth", "Phaser Depth", "Phaser", 0.f, 1.f, 0.6f);
    b.set(X_PH_FB, "ph_fb", "Phaser Feedback", "Phaser", 0.f, 0.95f, 0.4f);
    b.choice(X_PH_STAGES, "ph_stages", "Phaser Stages", "Phaser", { "4", "6", "8" }, 0);
    b.set(X_PH_MIX, "ph_mix", "Phaser Mix", "Phaser", 0.f, 1.f, 0.5f);

    b.toggle(X_CH_ON, "ch_on", "Chorus On", "Chorus", false);
    b.choice(X_CH_MODE, "ch_mode", "Chorus Mode", "Chorus", { "Chorus I", "Chorus II", "Ensemble", "Flanger" }, 0);
    b.set(X_CH_RATE, "ch_rate", "Chorus Rate", "Chorus", 0.05f, 6.f, 0.6f, 0.4f, "Hz");
    b.set(X_CH_DEPTH, "ch_depth", "Chorus Depth", "Chorus", 0.f, 1.f, 0.5f);
    b.set(X_CH_DELAY, "ch_delay", "Chorus Delay", "Chorus", 0.f, 1.f, 0.4f);
    b.set(X_CH_MIX, "ch_mix", "Chorus Mix", "Chorus", 0.f, 1.f, 0.5f);

    b.toggle(X_EQ_ON, "eq_on", "EQ On", "EQ", false);
    b.set(X_EQ_LOW, "eq_low", "EQ Low", "EQ", -15.f, 15.f, 0.f, 1.f, "dB");
    b.set(X_EQ_MIDF, "eq_midf", "EQ Mid Freq", "EQ", 150.f, 8000.f, 1000.f, 0.4f, "Hz");
    b.set(X_EQ_MID, "eq_mid", "EQ Mid", "EQ", -15.f, 15.f, 0.f, 1.f, "dB");
    b.set(X_EQ_HIGH, "eq_high", "EQ High", "EQ", -15.f, 15.f, 0.f, 1.f, "dB");

    b.toggle(X_DL_ON, "dl_on", "Delay On", "Delay", false);
    b.choice(X_DL_SYNCL, "dl_syncl", "Delay Sync L", "Delay", kSync, 7);
    b.choice(X_DL_SYNCR, "dl_syncr", "Delay Sync R", "Delay", kSync, 9);
    b.set(X_DL_TIMEL, "dl_timel", "Delay Time L", "Delay", 1.f, 2000.f, 300.f, 0.4f, "ms");
    b.set(X_DL_TIMER, "dl_timer", "Delay Time R", "Delay", 1.f, 2000.f, 450.f, 0.4f, "ms");
    b.set(X_DL_FB, "dl_fb", "Delay Feedback", "Delay", 0.f, 0.95f, 0.35f);
    b.toggle(X_DL_PING, "dl_ping", "Delay Ping-Pong", "Delay", true);
    b.set(X_DL_LP, "dl_lp", "Delay Tone", "Delay", 500.f, 20000.f, 8000.f, 0.3f, "Hz");
    b.set(X_DL_MIX, "dl_mix", "Delay Mix", "Delay", 0.f, 1.f, 0.3f);

    b.toggle(X_RV_ON, "rv_on", "Reverb On", "Reverb", false);
    b.set(X_RV_SIZE, "rv_size", "Reverb Size", "Reverb", 0.f, 1.f, 0.5f);
    b.set(X_RV_DAMP, "rv_damp", "Reverb Damping", "Reverb", 0.f, 1.f, 0.5f);
    b.set(X_RV_WIDTH, "rv_width", "Reverb Width", "Reverb", 0.f, 1.f, 1.f);
    b.set(X_RV_PRE, "rv_pre", "Reverb Pre-Delay", "Reverb", 0.f, 200.f, 10.f, 0.6f, "ms");
    b.set(X_RV_MIX, "rv_mix", "Reverb Mix", "Reverb", 0.f, 1.f, 0.25f);

    b.toggle(X_CP_ON, "cp_on", "Compressor On", "Compressor", false);
    b.set(X_CP_THR, "cp_thr", "Compressor Threshold", "Compressor", -40.f, 0.f, -14.f, 1.f, "dB");
    b.set(X_CP_RATIO, "cp_ratio", "Compressor Ratio", "Compressor", 1.f, 20.f, 3.f, 0.5f);
    b.set(X_CP_ATT, "cp_att", "Compressor Attack", "Compressor", 0.1f, 100.f, 8.f, 0.4f, "ms");
    b.set(X_CP_REL, "cp_rel", "Compressor Release", "Compressor", 10.f, 1000.f, 150.f, 0.4f, "ms");
    b.set(X_CP_MAKEUP, "cp_makeup", "Compressor Makeup", "Compressor", 0.f, 18.f, 0.f, 1.f, "dB");
    return b.defs;
}
} // namespace

const std::vector<ParamDef>& paramDefs() { static const std::vector<ParamDef> d = build(); return d; }

int paramIndex(const std::string& id)
{
    static const std::map<std::string, int> m = [] { std::map<std::string, int> r; const auto& d = paramDefs(); for (size_t i = 0; i < d.size(); ++i) r[d[i].id] = (int) i; return r; }();
    auto it = m.find(id);
    return it == m.end() ? -1 : it->second;
}

std::vector<float> defaultValues()
{
    std::vector<float> v(kNumParams);
    for (int i = 0; i < kNumParams; ++i) v[(size_t) i] = paramDefs()[(size_t) i].def;
    return v;
}

std::string formatValue(int index, float v)
{
    const auto& d = paramDefs()[(size_t) index];
    char buf[64];
    if (d.kind == kChoice) { int i = (int) std::lround(v); if (i < 0) i = 0; if (i >= (int) d.choices.size()) i = (int) d.choices.size() - 1; return d.choices[(size_t) i]; }
    if (d.kind == kToggle) return v > 0.5f ? "On" : "Off";
    if (d.kind == kInt) { std::snprintf(buf, sizeof buf, "%d%s%s", (int) std::lround(v), d.unit.empty() ? "" : " ", d.unit.c_str()); return buf; }
    if (d.unit == "Hz") { if (v >= 1000.f) std::snprintf(buf, sizeof buf, "%.2f kHz", v / 1000.f); else std::snprintf(buf, sizeof buf, "%.1f Hz", v); }
    else if (d.unit == "ms") { if (v >= 1000.f) std::snprintf(buf, sizeof buf, "%.2f s", v / 1000.f); else std::snprintf(buf, sizeof buf, "%.0f ms", v); }
    else if (d.unit == "dB" || d.unit == "ct" || d.unit == "deg") std::snprintf(buf, sizeof buf, "%.1f %s", v, d.unit.c_str());
    else if (d.lo < 0.f && d.hi <= 1.f) std::snprintf(buf, sizeof buf, "%+.0f%%", v * 100.f);
    else if (d.hi <= 1.f) std::snprintf(buf, sizeof buf, "%.0f%%", v * 100.f);
    else std::snprintf(buf, sizeof buf, "%.2f", v);
    return buf;
}
} // namespace va
