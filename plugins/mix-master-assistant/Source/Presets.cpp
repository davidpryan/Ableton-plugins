#include "Presets.h"
#include <algorithm>

namespace mma
{
namespace
{
using V = std::vector<std::pair<std::string, float>>;
V eq(float g1, float g2, float g3, float g4, float g5, float g6, float hp = 10)
{
    return { { "eq1_gain", g1 }, { "eq2_gain", g2 }, { "eq3_gain", g3 }, { "eq4_gain", g4 }, { "eq5_gain", g5 }, { "eq6_gain", g6 }, { "eq_hp", hp } };
}
V join(V a, const V& b) { a.insert(a.end(), b.begin(), b.end()); return a; }
V mb(float thresh, float ratio, float attack, float release)
{
    V v { { "mb_on", 1 }, { "mb_attack", attack }, { "mb_release", release } };
    for (int b = 1; b <= 4; ++b) { v.push_back({ "mb" + std::to_string(b) + "_thresh", thresh }); v.push_back({ "mb" + std::to_string(b) + "_ratio", ratio }); }
    return v;
}
V width(float w1, float w2, float w3, float w4)
{
    return { { "img_on", 1 }, { "mb1_width", w1 }, { "mb2_width", w2 }, { "mb3_width", w3 }, { "mb4_width", w4 } };
}
} // namespace

const std::vector<Preset>& factoryPresets()
{
    static const std::vector<Preset> p = {
        { "Init", "Basic", {} },
        // masters
        { "Streaming Master (-14 LUFS)", "Master", join(join(join(eq(0.5f, 0, -0.5f, 0, 0.5f, 1, 25), mb(-20, 1.5f, 20, 160)), width(80, 100, 105, 110)),
            { { "genre", 0 }, { "target", -14 }, { "lim_gain", 4 }, { "lim_style", 0 } }) },
        { "Pop Master (-9 LUFS)", "Master", join(join(join(eq(0.5f, -0.5f, 0, 0.5f, 1, 1.5f, 28), mb(-22, 1.8f, 15, 140)), width(70, 100, 110, 115)),
            { { "genre", 1 }, { "target", -9 }, { "lim_gain", 8 }, { "lim_style", 3 }, { "res_on", 1 }, { "res_depth", 25 } }) },
        { "Rock Master", "Master", join(join(eq(1, -1, -0.5f, 1, 1, 0.5f, 28), mb(-20, 1.8f, 20, 150)),
            { { "genre", 2 }, { "target", -10 }, { "lim_gain", 6 }, { "lim_style", 3 } }) },
        { "Hip-Hop Master", "Master", join(join(join(eq(2, 0.5f, -1, 0, 0.5f, 1, 22), mb(-22, 2, 10, 90)), width(50, 100, 105, 115)),
            { { "genre", 3 }, { "target", -8.5f }, { "lim_gain", 9 }, { "lim_style", 1 } }) },
        { "Electronic Club Master", "Master", join(join(join(eq(1.5f, 0, -0.5f, 0, 0.5f, 2, 25), mb(-24, 2.2f, 10, 80)), width(40, 100, 115, 125)),
            { { "genre", 4 }, { "target", -8 }, { "lim_gain", 10 }, { "lim_style", 7 } }) },
        { "Acoustic Master (dynamic)", "Master", join(join(eq(0.5f, 0.5f, 0, -0.5f, -0.5f, 0.5f, 25), mb(-16, 1.3f, 25, 200)),
            { { "genre", 5 }, { "target", -14 }, { "lim_gain", 3 }, { "lim_style", 2 } }) },
        { "Ambient Master (wide)", "Master", join(join(eq(-0.5f, 0.5f, 0, -0.5f, -1, 0, 20), width(90, 110, 125, 130)),
            { { "genre", 6 }, { "target", -16 }, { "lim_gain", 2 }, { "lim_style", 0 }, { "aeq_on", 1 }, { "aeq_tame", 25 }, { "aeq_recover", 15 } }) },
        { "Lo-Fi Tape Master", "Master", join(join(eq(-1, 1, 1, 0, -2, -4, 40), mb(-20, 2, 20, 200)),
            { { "genre", 7 }, { "target", -12 }, { "lim_gain", 5 }, { "lim_style", 5 }, { "eq_lp", 12000 } }) },
        { "Gentle Glue", "Master", join(mb(-18, 1.4f, 30, 250), { { "lim_gain", 2 }, { "lim_style", 5 } }) },
        { "Loud and Clean", "Master", join(join(mb(-24, 2, 15, 120), width(60, 100, 100, 110)),
            { { "res_on", 1 }, { "res_depth", 30 }, { "lim_gain", 10 }, { "lim_style", 6 }, { "target", -9 } }) },
        { "Auto EQ Polish", "Master", { { "aeq_on", 1 }, { "aeq_recover", 35 }, { "aeq_tame", 40 }, { "aeq_bias", 10 }, { "lim_gain", 3 } } },
        { "Tame Harsh Mix", "Master", { { "res_on", 1 }, { "res_depth", 55 }, { "res_lo", 1500 }, { "res_hi", 12000 }, { "res_sharp", 60 },
            { "aeq_on", 1 }, { "aeq_tame", 45 }, { "aeq_recover", 10 }, { "lim_gain", 3 } } },
        { "Mono-Safe Low End", "Master", join(width(0, 100, 100, 100), { { "mb_x1", 140 }, { "lim_gain", 2 } }) },
        { "16-bit CD Export", "Master", { { "lim_gain", 6 }, { "lim_ceiling", -0.3f }, { "lim_dither", 2 }, { "target", -10 } } },
        // channel strips (Mix mode)
        { "Vocal Smoother", "Mix", join(join(eq(0, -1.5f, 0, 1, 1.5f, 2, 90), mb(-24, 2.5f, 10, 120)),
            { { "mode", 1 }, { "res_on", 1 }, { "res_depth", 40 }, { "res_lo", 800 }, { "res_hi", 10000 }, { "mb4_ratio", 4 }, { "mb4_thresh", -30 }, { "lim_on", 0 } }) },
        { "Vocal De-Harsh", "Mix", { { "mode", 1 }, { "eq_hp", 100 }, { "res_on", 1 }, { "res_depth", 60 }, { "res_lo", 2000 }, { "res_hi", 9000 },
            { "res_sharp", 70 }, { "res_select", 70 }, { "lim_on", 0 } } },
        { "Bass Mono Tight", "Mix", join(join(eq(1, -1, -1, 0.5f, 0, 0, 30), width(0, 50, 100, 100)),
            { { "mode", 1 }, { "mb_on", 1 }, { "mb1_ratio", 3 }, { "mb1_thresh", -22 }, { "mb2_thresh", -24 }, { "mb_x1", 150 }, { "lim_on", 0 } }) },
        { "Drum Bus Punch", "Mix", join(join(eq(1.5f, -1, -1.5f, 0, 1, 1.5f, 30), mb(-20, 2, 25, 100)),
            { { "mode", 1 }, { "lim_gain", 2 }, { "lim_style", 1 } }) },
        { "Guitar Resonance Control", "Mix", join(eq(0, -1, 0, -0.5f, 0, 0, 90),
            { { "mode", 1 }, { "res_on", 1 }, { "res_depth", 45 }, { "res_lo", 500 }, { "res_hi", 8000 }, { "lim_on", 0 } }) },
        { "Wide Pad", "Mix", join(join(eq(0, -1, 0, 0, 0, 1, 100), width(60, 100, 135, 145)), { { "mode", 1 }, { "lim_on", 0 } }) },
        { "Piano Clarity", "Mix", join(eq(0, -1.5f, 0, 0.5f, 1, 1, 50), { { "mode", 1 }, { "res_on", 1 }, { "res_depth", 25 }, { "lim_on", 0 } }) },
        { "Synth Lead Focus", "Mix", join(eq(0, -1, 0, 1, 1, 0, 80), { { "mode", 1 }, { "res_on", 1 }, { "res_depth", 30 }, { "res_lo", 600 }, { "lim_on", 0 } }) },
    };
    return p;
}

std::vector<float> presetValues(const Preset& p)
{
    auto v = defaultValues();
    const auto& defs = paramDefs();
    for (const auto& kv : p.values)
    {
        const int i = paramIndex(kv.first);
        if (i >= 0) v[(size_t) i] = std::min(defs[(size_t) i].max, std::max(defs[(size_t) i].min, kv.second));
    }
    return v;
}
} // namespace mma
