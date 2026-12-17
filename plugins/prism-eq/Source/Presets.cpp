#include "Presets.h"

using namespace prism;
namespace presets
{
namespace
{
struct Builder
{
    Factory f; int n = 0;
    Builder (const char* name, const char* cat) { f.name = name; f.category = cat; }
    Builder& set (const juce::String& id, float v) { f.values.emplace_back (id, v); return *this; }
    Builder& band (BandType t, float freq, float gain, float q = 1.f, int slope = 3, Place pl = Place::Stereo)
    {
        set (params::bid (n, "on"), 1.f); set (params::bid (n, "type"), (float) (int) t);
        set (params::bid (n, "freq"), freq); set (params::bid (n, "gain"), gain); set (params::bid (n, "q"), q);
        set (params::bid (n, "slope"), (float) slope); set (params::bid (n, "place"), (float) (int) pl);
        ++n; return *this;
    }
    Builder& bell (float fr, float g, float q = 1.f, Place pl = Place::Stereo) { return band (BandType::Bell, fr, g, q, 3, pl); }
    Builder& lowShelf (float fr, float g, float q = 0.71f, Place pl = Place::Stereo) { return band (BandType::LowShelf, fr, g, q, 3, pl); }
    Builder& highShelf (float fr, float g, float q = 0.71f, Place pl = Place::Stereo) { return band (BandType::HighShelf, fr, g, q, 3, pl); }
    Builder& lowCut (float fr, int slope = 3, Place pl = Place::Stereo, float q = 0.71f) { return band (BandType::LowCut, fr, 0.f, q, slope, pl); }
    Builder& highCut (float fr, int slope = 3, Place pl = Place::Stereo, float q = 0.71f) { return band (BandType::HighCut, fr, 0.f, q, slope, pl); }
    Builder& notch (float fr, float q = 8.f) { return band (BandType::Notch, fr, 0.f, q, 3); }
    Builder& tilt (float fr, float g) { return band (BandType::TiltShelf, fr, g, 0.71f, 3); }
    Builder& flatTilt (float fr, float g) { return band (BandType::FlatTilt, fr, g, 0.71f, 3); }
    Builder& bandpass (float fr, float q, int slope = 1) { return band (BandType::BandPass, fr, 0.f, q, slope); }
    Builder& allpass (float fr, float q) { return band (BandType::AllPass, fr, 0.f, q, 3); }
    // dynamics for the last band
    Builder& dyn (float thr, float range, float atk = 8.f, float rel = 120.f, bool below = false, bool ext = false)
    {
        const int i = n - 1;
        set (params::bid (i, "dyn"), 1.f); set (params::bid (i, "thr"), thr); set (params::bid (i, "range"), range);
        set (params::bid (i, "atk"), atk); set (params::bid (i, "rel"), rel); set (params::bid (i, "below"), below ? 1.f : 0.f); set (params::bid (i, "sc"), ext ? 1.f : 0.f);
        return *this;
    }
    Builder& spectral (float thr, float range, float atk = 10.f, float rel = 100.f)
    {
        const int i = n - 1;
        set (params::bid (i, "dyn"), 2.f); set (params::bid (i, "thr"), thr); set (params::bid (i, "range"), range); set (params::bid (i, "atk"), atk); set (params::bid (i, "rel"), rel);
        return *this;
    }
    Builder& phase (int m) { return set ("phase", (float) m); }
    Builder& spacer (float amount, float depth, float thr = -55.f, float range = 30.f, int target = 0, float hp = 20.f, float lp = 20000.f, float atk = 15.f, float rel = 150.f)
    {
        set ("sp_on", 1.f); set ("sp_amount", amount); set ("sp_depth", depth); set ("sp_thr", thr); set ("sp_range", range);
        set ("sp_target", (float) target); set ("sp_hp", hp); set ("sp_lp", lp); set ("sp_atk", atk); set ("sp_rel", rel);
        return *this;
    }
    Builder& spacerShape (std::initializer_list<std::pair<int, float>> bands)    // 1-based band -> percent
    {
        for (auto& b : bands) set (params::sid (b.first - 1), b.second);
        return *this;
    }
};

std::vector<Factory> build()
{
    std::vector<Builder> v;
    auto add = [&] (Builder b) { v.push_back (std::move (b)); };
    constexpr auto Side = Place::Side;
    // ---- Utility
    add (Builder ("Init", "Utility"));
    add (Builder ("Low Cut 80 Hz", "Utility").lowCut (80.f, 3));
    add (Builder ("High Cut 16 kHz", "Utility").highCut (16000.f, 3));
    add (Builder ("Rumble + Hiss Filter", "Utility").lowCut (28.f, 5).highCut (18000.f, 4));
    add (Builder ("Tilt Brighter", "Utility").flatTilt (1000.f, 4.f));
    add (Builder ("Tilt Darker", "Utility").flatTilt (1000.f, -4.f));
    // ---- Mix
    add (Builder ("Gentle Smile", "Mix").lowShelf (90.f, 2.f).bell (400.f, -1.5f, 0.9f).highShelf (9000.f, 2.5f));
    add (Builder ("Air Lift", "Mix").highShelf (11000.f, 3.5f, 0.6f).bell (3500.f, 1.f, 0.8f));
    add (Builder ("Mud Cut", "Mix").bell (280.f, -3.5f, 1.2f).bell (500.f, -1.5f, 1.f));
    add (Builder ("Presence Boost", "Mix").bell (3200.f, 3.f, 1.1f).bell (6000.f, 1.5f, 1.f));
    add (Builder ("Warm Up", "Mix").lowShelf (160.f, 2.5f).highShelf (7000.f, -2.f));
    add (Builder ("Bright and Open", "Mix").lowCut (35.f).bell (250.f, -2.f, 0.9f).highShelf (8000.f, 3.f));
    add (Builder ("Telephone", "Creative").lowCut (500.f, 5, Place::Stereo, 1.f).highCut (3200.f, 5, Place::Stereo, 1.f).bell (1500.f, 5.f, 1.2f));
    add (Builder ("Lo-Fi Radio", "Creative").lowCut (160.f, 4).highCut (5200.f, 4).bell (1100.f, 4.f, 0.8f));
    add (Builder ("Walkie Talkie", "Creative").lowCut (700.f, 6, Place::Stereo, 1.4f).highCut (2800.f, 6, Place::Stereo, 1.4f).bell (1800.f, 6.f, 2.f));
    add (Builder ("Muffled Next Door", "Creative").highCut (1400.f, 4).lowShelf (120.f, 3.f));
    add (Builder ("Vowel: Ah", "Creative").bell (700.f, 8.f, 6.f).bell (1200.f, 6.f, 8.f).bell (2600.f, 4.f, 10.f));
    add (Builder ("Vowel: Ee", "Creative").bell (300.f, 8.f, 6.f).bell (2300.f, 8.f, 8.f).bell (3000.f, 5.f, 10.f));
    add (Builder ("Dub Filter Band", "Creative").bandpass (900.f, 1.4f, 3).bell (900.f, 5.f, 2.f));
    add (Builder ("Resonant Low Pass", "Creative").band (BandType::HighCut, 1200.f, 0.f, 4.f, 3, Place::Stereo));
    add (Builder ("Phase Smear", "Creative").allpass (200.f, 1.5f).allpass (800.f, 1.5f).allpass (3200.f, 1.5f).phase (PhaseNatural));
    // ---- Vocal
    add (Builder ("Vocal Clarity", "Vocal").lowCut (90.f, 3).bell (250.f, -2.f, 1.1f).bell (3500.f, 2.5f, 1.f).highShelf (10000.f, 2.f, 0.7f));
    add (Builder ("Vocal Air + De-Mud", "Vocal").lowCut (80.f, 3).bell (320.f, -3.f, 1.2f).bell (1800.f, 1.f, 0.9f).highShelf (12000.f, 4.f, 0.6f));
    add (Builder ("De-Ess (Dynamic)", "Vocal").lowCut (90.f).bell (6800.f, 0.f, 3.f).dyn (-34.f, -8.f, 1.5f, 60.f));
    add (Builder ("Tame Harshness (Dynamic)", "Vocal").bell (3100.f, 0.f, 2.f).dyn (-30.f, -5.f, 6.f, 120.f).bell (4500.f, 0.f, 3.f).dyn (-32.f, -4.f, 6.f, 120.f));
    add (Builder ("Intimate Whisper", "Vocal").lowCut (70.f).bell (200.f, 2.f, 0.8f).bell (5000.f, -2.f, 1.f).highShelf (10000.f, 3.f, 0.7f));
    add (Builder ("Radio Vocal", "Vocal").lowCut (150.f, 4).bell (2500.f, 4.f, 0.9f).highCut (9000.f, 3));
    add (Builder ("Resonance Control (Spectral)", "Vocal").lowCut (80.f).bell (2800.f, 0.f, 0.7f).spectral (-42.f, -9.f, 8.f, 90.f).bell (6000.f, 0.f, 0.7f).spectral (-48.f, -7.f, 8.f, 90.f));
    // ---- Drums
    add (Builder ("Kick Punch", "Drums").lowCut (30.f, 4).bell (60.f, 3.5f, 1.2f).bell (350.f, -4.f, 1.f).bell (3500.f, 3.f, 1.f));
    add (Builder ("Kick Tighten", "Drums").lowCut (35.f, 4).bell (90.f, 2.f, 1.4f).bell (250.f, -5.f, 1.2f).highCut (9000.f, 3));
    add (Builder ("Snare Crack", "Drums").lowCut (90.f).bell (200.f, 2.f, 1.2f).bell (900.f, -2.f, 1.f).bell (4500.f, 3.5f, 1.f).highShelf (10000.f, 2.f));
    add (Builder ("Snare Body", "Drums").lowCut (70.f).bell (180.f, 4.f, 1.f).bell (500.f, -3.f, 1.5f));
    add (Builder ("Hats Clean", "Drums").lowCut (500.f, 4).bell (9000.f, 2.f, 1.f).highShelf (13000.f, 1.5f));
    add (Builder ("Drum Bus Glue", "Drums").lowCut (30.f).lowShelf (80.f, 1.5f).bell (400.f, -2.f, 1.f).highShelf (9000.f, 1.5f));
    add (Builder ("Overhead Air", "Drums").lowCut (200.f, 4).bell (400.f, -1.5f, 1.f).highShelf (10000.f, 3.f, 0.6f));
    // ---- Bass
    add (Builder ("Bass Definition", "Bass").lowCut (28.f, 4).bell (90.f, 2.f, 1.2f).bell (250.f, -3.f, 1.f).bell (900.f, 3.f, 0.9f));
    add (Builder ("Sub Focus", "Bass").lowCut (24.f, 5).bell (55.f, 3.f, 1.4f).highCut (4000.f, 3));
    add (Builder ("808 Cleaner (Dynamic)", "Bass").lowCut (26.f, 5).bell (250.f, 0.f, 2.f).dyn (-26.f, -5.f, 5.f, 160.f).bell (55.f, 2.f, 1.5f));
    add (Builder ("Bass Mud Control", "Bass").bell (180.f, -3.f, 1.f).bell (350.f, -2.5f, 1.4f).bell (1000.f, 2.f, 0.9f));
    // ---- Instruments
    add (Builder ("Acoustic Guitar Sparkle", "Instruments").lowCut (80.f).bell (250.f, -2.5f, 1.f).bell (3000.f, 1.5f, 0.9f).highShelf (10000.f, 3.f, 0.6f));
    add (Builder ("Electric Guitar Cut-Through", "Instruments").lowCut (90.f, 4).bell (400.f, -2.f, 1.f).bell (2800.f, 3.f, 1.f).highCut (9500.f, 3));
    add (Builder ("Piano Clarity", "Instruments").lowCut (40.f).bell (300.f, -2.f, 1.f).bell (2500.f, 2.f, 0.8f).highShelf (9000.f, 2.f));
    add (Builder ("Pad Space", "Instruments").lowCut (120.f, 3).bell (500.f, -3.f, 0.8f).bell (3000.f, -2.f, 0.8f).highShelf (11000.f, 2.f));
    add (Builder ("Strings Silk", "Instruments").lowCut (60.f).bell (3500.f, -1.5f, 1.f).highShelf (8000.f, 2.5f, 0.6f));
    // ---- Master
    add (Builder ("Master Polish", "Master").phase (PhaseLinHigh).lowCut (24.f, 5).lowShelf (90.f, 1.f).bell (350.f, -1.f, 0.8f).highShelf (10000.f, 1.5f, 0.6f));
    add (Builder ("Master Low-End Tighten", "Master").phase (PhaseLinHigh).lowCut (28.f, 5).bell (160.f, -1.5f, 0.8f).lowCut (120.f, 3, Side));
    add (Builder ("Mono Bass (Side Low Cut)", "Master").phase (PhaseLinMed).lowCut (150.f, 4, Side));
    add (Builder ("Wide Highs (Side Shelf)", "Master").phase (PhaseLinMed).highShelf (7000.f, 3.f, 0.6f, Side).bell (300.f, -1.5f, 1.f, Side));
    add (Builder ("Mastering Brickwall 20 kHz", "Master").phase (PhaseLinMax).lowCut (20.f, 8).highCut (20000.f, 8));
    // ---- Dynamic
    add (Builder ("Dynamic Mud Control", "Dynamic").bell (300.f, 0.f, 1.2f).dyn (-28.f, -4.f, 15.f, 200.f));
    add (Builder ("Boxiness Expander", "Dynamic").bell (450.f, 0.f, 1.5f).dyn (-34.f, -5.f, 10.f, 150.f, true));
    add (Builder ("Auto Threshold Harshness", "Dynamic").bell (3500.f, 0.f, 2.f).dyn (-30.f, -6.f, 5.f, 110.f).set (params::bid (0, "auto"), 1.f));
    add (Builder ("Sidechain: Kick Ducks Bass", "Dynamic").bell (70.f, 0.f, 1.2f).dyn (-30.f, -8.f, 2.f, 120.f, false, true).bell (110.f, 0.f, 1.f).dyn (-30.f, -4.f, 2.f, 120.f, false, true));
    add (Builder ("Sidechain: Vocal Ducks Guitar", "Dynamic").bell (2000.f, 0.f, 0.9f).dyn (-34.f, -6.f, 8.f, 180.f, false, true).bell (3500.f, 0.f, 1.1f).dyn (-34.f, -4.f, 8.f, 180.f, false, true));
    add (Builder ("Spectral Harsh Tamer", "Dynamic").bell (3000.f, 0.f, 0.6f).spectral (-40.f, -10.f, 6.f, 80.f).bell (7000.f, 0.f, 0.7f).spectral (-45.f, -8.f, 6.f, 80.f));
    // ---- Spacer
    add (Builder ("Spacer: Vocal Pocket", "Spacer").spacer (65.f, 14.f, -52.f, 28.f, 0).spacerShape ({ {1, 0.f}, {2, 0.f}, {3, 0.f}, {4, 0.f}, {5, 0.f}, {6, 0.f}, {7, 10.f}, {8, 30.f} }));
    add (Builder ("Spacer: Kick Pocket", "Spacer").spacer (70.f, 12.f, -50.f, 24.f, 0, 20.f, 400.f, 4.f, 90.f).spacerShape ({ {20, 30.f}, {21, 0.f}, {22, 0.f}, {23, 0.f}, {24, 0.f}, {25, 0.f}, {26, 0.f}, {27, 0.f}, {28, 0.f}, {29, 0.f}, {30, 0.f}, {31, 0.f}, {32, 0.f} }));
    add (Builder ("Spacer: Pad Under Lead (Mid)", "Spacer").spacer (60.f, 10.f, -55.f, 28.f, 1, 150.f, 12000.f));
    add (Builder ("Spacer: Wide Sides Open Up", "Spacer").spacer (55.f, 9.f, -55.f, 28.f, 2, 100.f, 14000.f));
    // ---- Wave 2: air, character, split EQ, pitch tracking, masking
    auto W = [] (int id) { return params::wid (id); };
    add (Builder ("Air Band: Silk", "Air").set (W (AirOn), 1.f).set (W (AirFreq), 12000.f).set (W (AirGain), 4.f).set (W (AirColour), 25.f));
    add (Builder ("Air Band: Open Top", "Air").set (W (AirOn), 1.f).set (W (AirFreq), 16000.f).set (W (AirGain), 6.f).set (W (AirColour), 0.f));
    add (Builder ("Air Band: Excited Vocal", "Air").set (W (AirOn), 1.f).set (W (AirFreq), 9000.f).set (W (AirGain), 2.5f).set (W (AirColour), 60.f).lowCut (80.f));
    add (Builder ("Character: Pultec Lo/Hi", "Character").set (W (ChStyle), 1.f));
    add (Builder ("Character: Neve 1073", "Character").set (W (ChStyle), 2.f));
    add (Builder ("Character: API 550 Punch", "Character").set (W (ChStyle), 3.f));
    add (Builder ("Character: SSL Brit", "Character").set (W (ChStyle), 4.f));
    add (Builder ("Character: Baxandall Smile", "Character").set (W (ChStyle), 5.f).set (W (ChAmount), 80.f));
    add (Builder ("Character: Tube Warmth", "Character").set (W (ChStyle), 6.f));
    add (Builder ("Character: Tape Head Bump", "Character").set (W (ChStyle), 7.f));
    add (Builder ("Split: Snappier Drums", "Split EQ").set (W (TsOn), 1.f).set (W (TsTMid), 4.f).set (W (TsTHi), 3.f).set (W (TsNLo), 1.5f).set (W (TsNHi), -2.f));
    add (Builder ("Split: Softer Attack", "Split EQ").set (W (TsOn), 1.f).set (W (TsTMid), -4.f).set (W (TsTHi), -5.f).set (W (TsNHi), 1.5f));
    add (Builder ("Split: Bright Hits, Dark Body", "Split EQ").set (W (TsOn), 1.f).set (W (TsMidF), 3500.f).set (W (TsTHi), 5.f).set (W (TsNHi), -4.f).set (W (TsNLo), 2.f));
    add (Builder ("Split: Pluck Clarity", "Split EQ").set (W (TsOn), 1.f).set (W (TsSens), 70.f).set (W (TsTMid), 3.f).set (W (TsNMid), -2.f).set (W (TsNLo), -1.5f));
    add (Builder ("Pitch: Vocal Presence Follow", "Pitch").set (W (PtOn), 1.f).set (W (Pt1Gain), 1.5f).set (W (Pt2Gain), 2.5f).set (W (Pt3Gain), 2.f).set (W (Pt4Gain), 1.5f));
    add (Builder ("Pitch: Tame Nasal Harmonics", "Pitch").set (W (PtOn), 1.f).set (W (Pt2Mult), 3.f).set (W (Pt2Gain), -4.f).set (W (Pt2Q), 4.f).set (W (Pt3Mult), 5.f).set (W (Pt3Gain), -3.f));
    add (Builder ("Pitch: Bass Fundamental Lock", "Pitch").set (W (PtOn), 1.f).set (W (PtMin), 40.f).set (W (PtMax), 300.f).set (W (Pt1Gain), 3.f).set (W (Pt1Q), 3.f).set (W (Pt2Gain), 1.5f).set (W (Pt3Gain), 0.f));
    add (Builder ("Masking: Clear the Mix", "Masking").set (W (MkScope), 1.f).set (W (MkDepth), 6.f).set (W (MkBands), 4.f));
    std::vector<Factory> out;
    for (auto& b : v) out.push_back (b.f);
    return out;
}
} // namespace

const std::vector<Factory>& factory()
{
    static const std::vector<Factory> f = build();
    return f;
}

void resetToDefaults (PrismEqProcessor& p)
{
    for (auto* par : p.getParameters())
        if (auto* r = dynamic_cast<juce::RangedAudioParameter*> (par))
            { r->beginChangeGesture(); r->setValueNotifyingHost (r->getDefaultValue()); r->endChangeGesture(); }
}

void applyFactory (PrismEqProcessor& p, int index)
{
    const auto& all = factory();
    if (index < 0 || index >= (int) all.size()) return;
    p.undo.beginNewTransaction ("Load preset");
    resetToDefaults (p);
    p.clearSmart(); p.clearMatch();
    for (auto& kv : all[(size_t) index].values)
        if (auto* par = p.apvts.getParameter (kv.first))
            { par->beginChangeGesture(); par->setValueNotifyingHost (par->convertTo0to1 (kv.second)); par->endChangeGesture(); }
    p.requestRecompute();
}

juce::File userDir()
{
    auto d = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Prism EQ").getChildFile ("Presets");
    d.createDirectory();
    return d;
}

juce::Array<juce::File> userPresets()
{
    juce::Array<juce::File> r;
    for (auto& f : userDir().findChildFiles (juce::File::findFiles, false, "*.peqpreset")) r.add (f);
    r.sort();
    return r;
}

bool saveUser (PrismEqProcessor& p, const juce::String& name)
{
    p.saveExtraState();
    auto xml = p.apvts.copyState().createXml();
    if (xml == nullptr) return false;
    return xml->writeTo (userDir().getChildFile (juce::File::createLegalFileName (name) + ".peqpreset"));
}

bool loadUser (PrismEqProcessor& p, const juce::File& f)
{
    if (auto xml = juce::XmlDocument::parse (f))
        if (xml->hasTagName (p.apvts.state.getType()))
        {
            p.undo.beginNewTransaction ("Load preset");
            p.applyPresetState (juce::ValueTree::fromXml (*xml));
            return true;
        }
    return false;
}
} // namespace presets
