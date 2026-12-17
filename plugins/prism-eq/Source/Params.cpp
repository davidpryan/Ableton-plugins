#include "Params.h"

using namespace prism;
namespace params
{
using NR = juce::NormalisableRange<float>;
static NR logRange (float lo, float hi)
{
    return NR (lo, hi,
        [] (float s, float e, float v) { return s * std::pow (e / s, v); },
        [] (float s, float e, float v) { return std::log (v / s) / std::log (e / s); },
        [lo, hi] (float, float, float v) { return juce::jlimit (lo, hi, v); });
}

static juce::String hzText (float v, int)
{
    if (v >= 1000.f) return juce::String (v / 1000.f, v >= 10000.f ? 1 : 2) + " kHz";
    return juce::String (v, v >= 100.f ? 0 : 1) + " Hz";
}
static juce::String dbText (float v, int) { return (v > 0.005f ? "+" : "") + juce::String (v, 1) + " dB"; }
static juce::String msText (float v, int) { return v >= 1000.f ? juce::String (v / 1000.f, 2) + " s" : juce::String (v, v < 10.f ? 1 : 0) + " ms"; }
static juce::String pctText (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; }
static juce::String qText (float v, int) { return juce::String (v, 2); }
static juce::String xText (float v, int) { return juce::String (v, 2) + "x"; }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using APF = juce::AudioParameterFloat; using APC = juce::AudioParameterChoice; using APB = juce::AudioParameterBool; using API = juce::AudioParameterInt;
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto id = [] (const juce::String& s) { return juce::ParameterID (s, 1); };
    auto fl = [&] (const juce::String& i, const juce::String& n, NR r, float d, juce::String (*f) (float, int))
    {
        l.add (std::make_unique<APF> (id (i), n, r, d, juce::AudioParameterFloatAttributes().withStringFromValueFunction (f)));
    };
    auto choice = [&] (const juce::String& i, const juce::String& n, const juce::StringArray& s, int d) { l.add (std::make_unique<APC> (id (i), n, s, d)); };
    auto boolean = [&] (const juce::String& i, const juce::String& n, bool d) { l.add (std::make_unique<APB> (id (i), n, d)); };

    // first eight appear first in Live's Configure mode
    fl ("out", "Output Gain", NR (-24.f, 24.f, 0.01f), 0.f, dbText);
    fl ("scale", "EQ Gain Scale", NR (0.f, 200.f, 0.1f), 100.f, pctText);
    choice ("phase", "Phase Mode", { "Zero Latency", "Natural Phase", "Linear Phase Low", "Linear Phase Medium", "Linear Phase High", "Linear Phase Max" }, 0);
    boolean ("autogain", "Auto Gain", false);
    fl (bid (0, "gain"), "Band 1 Gain", NR (-30.f, 30.f, 0.01f), 0.f, dbText);
    fl (bid (0, "freq"), "Band 1 Frequency", logRange (10.f, 30000.f), 30.f, hzText);
    fl (bid (0, "q"), "Band 1 Q", logRange (0.025f, 40.f), 1.f, qText);
    fl ("sp_amount", "Spacer Amount", NR (0.f, 100.f, 0.1f), 60.f, pctText);

    for (int i = 0; i < kBands; ++i)
    {
        const juce::String n = "Band " + juce::String (i + 1) + " ";
        const float defF = 20.f * std::pow (1000.f, (i + 0.5f) / kBands);
        boolean (bid (i, "on"), n + "On", false);
        juce::StringArray types; for (int t = 0; t < kNumTypes; ++t) types.add (typeName (t));
        choice (bid (i, "type"), n + "Type", types, 0);
        if (i != 0)
        {
            fl (bid (i, "gain"), n + "Gain", NR (-30.f, 30.f, 0.01f), 0.f, dbText);
            fl (bid (i, "freq"), n + "Frequency", logRange (10.f, 30000.f), defF, hzText);
            fl (bid (i, "q"), n + "Q", logRange (0.025f, 40.f), 1.f, qText);
        }
        juce::StringArray sl; for (int s = 0; s < kNumSlopes; ++s) sl.add (slopeName (s));
        choice (bid (i, "slope"), n + "Slope", sl, 3);
        choice (bid (i, "place"), n + "Stereo Placement", { "Stereo", "Left", "Right", "Mid", "Side" }, 0);
        choice (bid (i, "dyn"), n + "Dynamics", { "Off", "Dynamic", "Spectral" }, 0);
        fl (bid (i, "thr"), n + "Threshold", NR (-80.f, 0.f, 0.1f), -30.f, dbText);
        fl (bid (i, "range"), n + "Dynamic Range", NR (-30.f, 30.f, 0.1f), -6.f, dbText);
        fl (bid (i, "atk"), n + "Attack", logRange (0.1f, 500.f), 10.f, msText);
        fl (bid (i, "rel"), n + "Release", logRange (5.f, 2000.f), 150.f, msText);
        boolean (bid (i, "below"), n + "Below Threshold", false);
        boolean (bid (i, "auto"), n + "Auto Threshold", false);
        boolean (bid (i, "sc"), n + "External Sidechain", false);
    }
    l.add (std::make_unique<API> (id ("solo"), "Band Solo", 0, kBands, 0));
    boolean ("bypass", "Bypass", false);

    // smart
    boolean ("sm_on", "Smart On", false);
    {
        juce::StringArray p; for (auto& d : profiles()) p.add (d.name);
        juce::StringArray g; for (auto& d : genres()) g.add (d.name);
        choice ("sm_profile", "Smart Profile", p, 0);
        choice ("sm_genre", "Smart Genre", g, 0);
    }
    fl ("sm_amount", "Smart Amount", NR (0.f, 150.f, 0.1f), 100.f, pctText);
    boolean ("sm_group", "Smart Group Mode", false);
    fl ("sm_unmask", "Smart Unmask", NR (0.f, 100.f, 0.1f), 60.f, pctText);
    l.add (std::make_unique<API> (id ("grp"), "Group", 0, 8, 0));
    l.add (std::make_unique<API> (id ("prio"), "Group Priority", 1, 5, 2));
    // match
    boolean ("mt_on", "Match On", false);
    fl ("mt_amount", "Match Amount", NR (0.f, 150.f, 0.1f), 100.f, pctText);
    fl ("mt_smooth", "Match Smoothing", NR (0.f, 100.f, 0.1f), 30.f, pctText);
    // spacer
    boolean ("sp_on", "Spacer On", false);
    fl ("sp_depth", "Spacer Depth", NR (0.f, 36.f, 0.1f), 18.f, [] (float v, int) { return juce::String (v, 1) + " dB"; });
    fl ("sp_thr", "Spacer Threshold", NR (-90.f, -10.f, 0.1f), -55.f, dbText);
    fl ("sp_range", "Spacer Range", NR (3.f, 60.f, 0.1f), 30.f, [] (float v, int) { return juce::String (v, 1) + " dB"; });
    fl ("sp_atk", "Spacer Attack", logRange (1.f, 500.f), 15.f, msText);
    fl ("sp_rel", "Spacer Release", logRange (10.f, 3000.f), 150.f, msText);
    fl ("sp_hp", "Spacer SC Low Cut", logRange (20.f, 2000.f), 20.f, hzText);
    fl ("sp_lp", "Spacer SC High Cut", logRange (1000.f, 20000.f), 20000.f, hzText);
    choice ("sp_target", "Spacer Target", { "Stereo", "Mid", "Side" }, 0);
    choice ("sp_scmode", "Spacer Sidechain Mode", { "Stereo", "Mid", "Side" }, 0);
    for (int i = 0; i < kSpacerBands; ++i) fl (sid (i), "Spacer Band " + juce::String (i + 1), NR (0.f, 100.f, 0.1f), 100.f, pctText);

    // wave 2 (appended, so projects saved before it load unchanged)
    for (int i = 0; i < W2Count; ++i)
    {
        const auto& d = w2Def (i);
        const juce::String pid (d.id), nm (d.name);
        switch (d.kind)
        {
            case W2Bool: boolean (pid, nm, d.def > 0.5f); break;
            case W2Choice:
            {
                juce::StringArray c;
                if (i == ChStyle) for (int k = 0; k < kCharStyles; ++k) c.add (charStyleName (k));
                else c = { "Same group", "All instances" };
                choice (pid, nm, c, (int) d.def); break;
            }
            case W2Int: l.add (std::make_unique<API> (id (pid), nm, (int) d.lo, (int) d.hi, (int) d.def)); break;
            default:
            {
                juce::String (*f) (float, int) = d.unit == UnitDb ? dbText : d.unit == UnitHz ? hzText : d.unit == UnitMs ? msText : d.unit == UnitPct ? pctText
                    : d.unit == UnitX ? xText : qText;
                fl (pid, nm, d.log ? logRange (d.lo, d.hi) : NR (d.lo, d.hi, 0.01f), d.def, f);
            }
        }
    }
    return l;
}

void Cache::bind (juce::AudioProcessorValueTreeState& s)
{
    auto g = [&] (const juce::String& i) { auto* p = s.getRawParameterValue (i); jassert (p != nullptr); return p; };
    for (int i = 0; i < kBands; ++i)
    {
        auto& b = band[i];
        b.on = g (bid (i, "on")); b.type = g (bid (i, "type")); b.freq = g (bid (i, "freq")); b.gain = g (bid (i, "gain")); b.q = g (bid (i, "q"));
        b.slope = g (bid (i, "slope")); b.place = g (bid (i, "place")); b.dyn = g (bid (i, "dyn")); b.thr = g (bid (i, "thr")); b.range = g (bid (i, "range"));
        b.atk = g (bid (i, "atk")); b.rel = g (bid (i, "rel")); b.below = g (bid (i, "below")); b.autoThr = g (bid (i, "auto")); b.sc = g (bid (i, "sc"));
    }
    out = g ("out"); scale = g ("scale"); phase = g ("phase"); autogain = g ("autogain"); solo = g ("solo"); bypass = g ("bypass");
    smOn = g ("sm_on"); smProfile = g ("sm_profile"); smGenre = g ("sm_genre"); smAmount = g ("sm_amount"); smGroup = g ("sm_group"); smUnmask = g ("sm_unmask");
    grp = g ("grp"); prio = g ("prio");
    mtOn = g ("mt_on"); mtAmount = g ("mt_amount"); mtSmooth = g ("mt_smooth");
    spOn = g ("sp_on"); spAmount = g ("sp_amount"); spDepth = g ("sp_depth"); spThr = g ("sp_thr"); spRange = g ("sp_range"); spAtk = g ("sp_atk"); spRel = g ("sp_rel");
    spHp = g ("sp_hp"); spLp = g ("sp_lp"); spTarget = g ("sp_target"); spScMode = g ("sp_scmode");
    for (int i = 0; i < kSpacerBands; ++i) spBand[i] = g (sid (i));
    for (int i = 0; i < W2Count; ++i) w2[i] = g (wid (i));
}

void fillEngineParams (const Cache& c, EngineParams& p)
{
    for (int i = 0; i < kBands; ++i)
    {
        const auto& s = c.band[i];
        BandParams& b = p.bands[i];
        b.on = s.on->load() > 0.5f;
        b.type = (BandType) juce::jlimit (0, kNumTypes - 1, (int) s.type->load());
        b.freq = s.freq->load(); b.gainDb = s.gain->load(); b.q = s.q->load();
        b.slope = juce::jlimit (0, kNumSlopes - 1, (int) s.slope->load());
        b.place = (Place) juce::jlimit (0, 4, (int) s.place->load());
        b.dyn = (DynKind) juce::jlimit (0, 2, (int) s.dyn->load());
        b.thr = s.thr->load(); b.range = s.range->load(); b.atk = s.atk->load(); b.rel = s.rel->load();
        b.below = s.below->load() > 0.5f; b.autoThr = s.autoThr->load() > 0.5f; b.extSc = s.sc->load() > 0.5f;
    }
    p.phase = (int) c.phase->load();
    p.outDb = c.out->load();
    p.scale = c.scale->load() * 0.01f;
    p.autoGain = c.autogain->load() > 0.5f;
    p.solo = (int) c.solo->load() - 1;
    p.bypass = c.bypass->load() > 0.5f;
    auto& sp = p.spacer;
    sp.on = c.spOn->load() > 0.5f; sp.amount = c.spAmount->load() * 0.01f; sp.depth = c.spDepth->load(); sp.thr = c.spThr->load(); sp.range = c.spRange->load();
    sp.atk = c.spAtk->load(); sp.rel = c.spRel->load(); sp.scHp = c.spHp->load(); sp.scLp = c.spLp->load();
    sp.target = (int) c.spTarget->load(); sp.scMode = (int) c.spScMode->load();
    for (int i = 0; i < kSpacerBands; ++i) sp.band[i] = c.spBand[i]->load() * 0.01f;
    float w[W2Count];
    for (int i = 0; i < W2Count; ++i) w[i] = c.w2[i]->load();
    fillWave2 (w, p.w2);
}
} // namespace params
