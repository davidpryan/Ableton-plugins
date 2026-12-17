#pragma once
#include <vector>

namespace gd
{
// Every preset stores all parameters; the builder methods switch a module on and set its values.
struct Preset
{
    const char* name; const char* category;
    float dnOn = 0, dnAmount = 12, dnSens = 0.5f, dnSmooth = 0.5f, dnSource = 0;                       // source: 0 Adaptive, 1 Learned
    float gtOn = 0, gtMode = 0, gtThresh = -45, gtRatio = 4, gtRange = 40, gtAttack = 0.5f, gtHold = 50, gtRelease = 150, gtHyst = 3, gtHp = 20, gtLp = 20000;  // mode: 0 Gate, 1 Expander
    float dbOn = 0, dbAmount = 9, dbThresh = -40;
    float dsOn = 0, dsMode = 0, dsFreq = 6500, dsWidth = 1.5f, dsThresh = -28, dsRange = 10;           // mode: 0 Split-band, 1 Wideband
    float output = 0;

    Preset& denoise (float amount, float sens, float smooth, int source = 0) { dnOn = 1; dnAmount = amount; dnSens = sens; dnSmooth = smooth; dnSource = (float) source; return *this; }
    Preset& gate (float thr, float range, float atk, float hold, float rel, float hyst = 3.f, float hp = 20.f, float lp = 20000.f)
    { gtOn = 1; gtMode = 0; gtThresh = thr; gtRange = range; gtAttack = atk; gtHold = hold; gtRelease = rel; gtHyst = hyst; gtHp = hp; gtLp = lp; return *this; }
    Preset& expander (float thr, float ratio, float range, float atk, float hold, float rel, float hp = 20.f, float lp = 20000.f)
    { gtOn = 1; gtMode = 1; gtThresh = thr; gtRatio = ratio; gtRange = range; gtAttack = atk; gtHold = hold; gtRelease = rel; gtHp = hp; gtLp = lp; return *this; }
    Preset& debreath (float amount, float thr) { dbOn = 1; dbAmount = amount; dbThresh = thr; return *this; }
    Preset& deess (float freq, float width, float thr, float range, bool wide = false) { dsOn = 1; dsFreq = freq; dsWidth = width; dsThresh = thr; dsRange = range; dsMode = wide ? 1.f : 0.f; return *this; }
    Preset& out (float db) { output = db; return *this; }
};

inline Preset mk (const char* name, const char* cat) { Preset p; p.name = name; p.category = cat; return p; }

inline const std::vector<Preset>& getFactoryPresets()
{
    static const std::vector<Preset> presets = {
        mk ("Init", "Utility"),
        // ---- De-ess
        mk ("De-ess Gentle", "De-ess").deess (6500, 1.5f, -30, 6),
        mk ("De-ess Standard", "De-ess").deess (6500, 1.5f, -30, 10),
        mk ("De-ess Hard", "De-ess").deess (6800, 1.2f, -36, 18),
        mk ("Female Vocal Esses", "De-ess").deess (7800, 1.4f, -32, 10),
        mk ("Male Vocal Esses", "De-ess").deess (5600, 1.4f, -30, 10),
        mk ("Narrow Sizzle Tamer", "De-ess").deess (8600, 3.f, -34, 8),
        mk ("Broad Wideband De-ess", "De-ess").deess (6500, 0.8f, -32, 8, true),
        mk ("Podcast Ess Control", "De-ess").deess (6200, 1.3f, -30, 12).out (0.f),
        // ---- Breath
        mk ("Breath Tamer", "Breath").debreath (9, -40),
        mk ("Breath Heavy", "Breath").debreath (16, -34),
        mk ("Breath Light", "Breath").debreath (5, -44),
        mk ("Vocal Clean-up", "Breath").debreath (8, -40).deess (6500, 1.5f, -30, 8),
        // ---- Gate / expander for sources
        mk ("Tight Drum Gate", "Gate").gate (-32, 60, 0.1f, 25, 90, 4),
        mk ("Kick Gate", "Gate").gate (-30, 60, 0.1f, 40, 120, 4, 40, 3000),
        mk ("Snare Gate", "Gate").gate (-28, 60, 0.1f, 60, 140, 5, 150, 12000),
        mk ("Tom Gate", "Gate").gate (-30, 50, 0.2f, 120, 250, 5, 60, 8000),
        mk ("Guitar Amp Hush", "Gate").gate (-50, 40, 0.5f, 60, 180, 4, 80, 8000),
        mk ("Bass Amp Gate", "Gate").gate (-48, 40, 0.8f, 80, 220, 4, 30, 2500),
        mk ("Gentle Expander", "Gate").expander (-42, 2.f, 18, 1.f, 40, 180),
        mk ("Vocal Expander", "Gate").expander (-48, 2.5f, 24, 2.f, 80, 220, 100, 12000),
        mk ("Spoken Word Gate", "Gate").gate (-46, 30, 2.f, 120, 250, 4, 90, 14000),
        // ---- Denoise
        mk ("Hiss Remover", "Denoise").denoise (12, 0.5f, 0.6f),
        mk ("Room Tone Reduce", "Denoise").denoise (10, 0.45f, 0.65f),
        mk ("Learned Noise Print", "Denoise").denoise (16, 0.55f, 0.55f, 1),
        mk ("Heavy Cleanup", "Denoise").denoise (24, 0.8f, 0.7f),
        // ---- Chains
        mk ("Podcast Voice Chain", "Chain").denoise (10, 0.45f, 0.65f).gate (-50, 20, 3.f, 150, 280, 4, 80, 14000).debreath (8, -40).deess (6200, 1.3f, -30, 10),
        mk ("Voice-over Booth", "Chain").denoise (12, 0.5f, 0.65f).expander (-52, 2.f, 18, 2.f, 80, 250, 80, 14000).debreath (10, -40).deess (6500, 1.5f, -30, 9),
        mk ("Dialogue Cleanup", "Chain").denoise (14, 0.6f, 0.6f).gate (-48, 30, 2.f, 120, 220, 4, 90, 12000).deess (6000, 1.2f, -32, 8, true),
        mk ("Live Take Rescue", "Chain").denoise (8, 0.4f, 0.7f).expander (-44, 1.8f, 14, 1.5f, 60, 200).debreath (6, -42).deess (6800, 1.4f, -32, 8),
    };
    return presets;
}
} // namespace gd
