#include "Presets.h"
#include <initializer_list>
#include <utility>

namespace seed
{
namespace
{
using Set = std::initializer_list<std::pair<Gene, float>>;

FactoryPreset make(const char* cat, const char* name, Set values, bool tonal = true)
{
    FactoryPreset p { cat, name, defaultGenome(), tonal };
    for (auto& v : values) p.genome[(size_t) v.first] = v.second;
    return p;
}
} // namespace

// Shape values: 0 sine, 0.33 triangle, 0.66 saw, 1 square.
// Tonal pitch is one of 15 steps, value = step / 14: 0 = -24 st, 0.2143 = -12, 0.4286 = 0,
// 0.7143 = +7, 0.7857 = +12, 0.9286 = +19, 1 = +24.
const std::vector<FactoryPreset>& factoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
        make("Seeds", "First Seed", { { Osc1Pitch, 0.4286f }, { Osc2Pitch, 0.4286f } }),
        make("Seeds", "Bare Sine", { { Osc1Wave, 0.0f }, { Osc2Level, 0.0f }, { Osc1Pitch, 0.4286f }, { Osc2Pitch, 0.4286f },
                                     { Cutoff, 1.0f }, { ReverbMix, 0.0f }, { Detune, 0.0f } }),
        make("Seeds", "Saw Sprout", { { Osc1Pitch, 0.4286f }, { Osc2Pitch, 0.7857f }, { Osc2Level, 0.35f }, { Cutoff, 0.62f },
                                      { FilterEnv, 0.7f }, { ModDecay, 0.42f } }),

        make("Pads", "Moss Pad", { { Osc1Wave, 0.62f }, { Osc2Wave, 0.7f }, { Osc1Pitch, 0.4286f }, { Osc2Pitch, 0.4286f }, { Detune, 0.45f },
                                   { Cutoff, 0.55f }, { Resonance, 0.15f }, { AmpAttack, 0.55f }, { AmpDecay, 0.6f }, { AmpSustain, 0.85f },
                                   { AmpRelease, 0.62f }, { LfoRate, 0.25f }, { LfoFilter, 0.35f }, { Chorus, 0.6f }, { ReverbMix, 0.55f },
                                   { ReverbSize, 0.8f }, { Spread, 0.7f } }),
        make("Pads", "Glass Canopy", { { Osc1Wave, 0.33f }, { Osc2Wave, 0.0f }, { Osc1Pitch, 0.4286f }, { Osc2Pitch, 0.9286f }, { Osc2Level, 0.35f },
                                       { FmAmount, 0.18f }, { Cutoff, 0.8f }, { AmpAttack, 0.5f }, { AmpSustain, 0.8f }, { AmpRelease, 0.65f },
                                       { Chorus, 0.4f }, { ReverbMix, 0.6f }, { ReverbSize, 0.9f }, { DelayMix, 0.35f }, { DelayTime, 0.7f } }),
        make("Pads", "Night Bloom", { { Osc1Wave, 0.66f }, { Osc2Wave, 0.95f }, { Osc1Pitch, 0.4286f }, { Osc2Pitch, 0.2143f }, { Detune, 0.3f },
                                      { FilterType, 0.0f }, { Cutoff, 0.45f }, { Resonance, 0.45f }, { FilterEnv, 0.68f }, { ModAttack, 0.6f },
                                      { ModDecay, 0.75f }, { AmpAttack, 0.6f }, { AmpRelease, 0.7f }, { NoiseLevel, 0.25f }, { NoiseColour, 0.3f },
                                      { ReverbMix, 0.65f }, { ReverbSize, 0.85f }, { Spread, 0.8f } }),
        make("Pads", "Pollen Drift", { { Osc1Wave, 0.5f }, { Osc2Wave, 0.2f }, { Osc1Pitch, 0.4286f }, { Osc2Pitch, 0.7143f }, { Osc2Level, 0.4f },
                                       { Cutoff, 0.6f }, { LfoRate, 0.15f }, { LfoShape, 0.9f }, { LfoFilter, 0.5f }, { AmpAttack, 0.65f },
                                       { AmpRelease, 0.7f }, { Chorus, 0.7f }, { ReverbMix, 0.5f }, { DelayMix, 0.4f }, { DelayFeedback, 0.55f } }),

        make("Keys and Bells", "Dew Bell", { { Osc1Wave, 0.0f }, { Osc2Wave, 0.0f }, { Osc1Pitch, 0.4286f }, { Osc2Pitch, 0.9286f }, { Osc2Level, 0.0f },
                                             { FmAmount, 0.35f }, { FmEnv, 0.78f }, { ModDecay, 0.45f }, { AmpAttack, 0.0f }, { AmpDecay, 0.68f },
                                             { AmpSustain, 0.0f }, { AmpRelease, 0.55f }, { Cutoff, 0.95f }, { ReverbMix, 0.35f } }),
        make("Keys and Bells", "Seed Pod Keys", { { Osc1Wave, 0.25f }, { Osc2Wave, 0.0f }, { Osc1Pitch, 0.4286f }, { Osc2Pitch, 0.7857f }, { Osc2Level, 0.3f },
                                                  { FmEnv, 0.66f }, { ModDecay, 0.38f }, { AmpAttack, 0.0f }, { AmpDecay, 0.62f }, { AmpSustain, 0.25f },
                                                  { AmpRelease, 0.4f }, { Cutoff, 0.7f }, { Chorus, 0.35f }, { ReverbMix, 0.25f } }),
        make("Keys and Bells", "Frost Mallet", { { Osc1Wave, 0.33f }, { Osc2Wave, 0.0f }, { Osc1Pitch, 0.4286f }, { Osc2Pitch, 1.0f }, { Osc2Level, 0.2f },
                                                 { FmAmount, 0.25f }, { FmEnv, 0.75f }, { ModDecay, 0.25f }, { AmpAttack, 0.0f }, { AmpDecay, 0.5f },
                                                 { AmpSustain, 0.0f }, { AmpRelease, 0.42f }, { Cutoff, 0.85f }, { DelayMix, 0.3f }, { ReverbMix, 0.3f } }),

        make("Plucks", "Thorn Pluck", { { Osc1Wave, 0.66f }, { Osc2Wave, 1.0f }, { Osc1Pitch, 0.4286f }, { Osc2Pitch, 0.7857f }, { Osc2Level, 0.3f },
                                        { Cutoff, 0.35f }, { Resonance, 0.35f }, { FilterEnv, 0.85f }, { ModDecay, 0.3f }, { AmpAttack, 0.0f },
                                        { AmpDecay, 0.42f }, { AmpSustain, 0.0f }, { AmpRelease, 0.32f }, { DelayMix, 0.35f }, { DelayTime, 0.55f } }),
        make("Plucks", "Rain Drop", { { Osc1Wave, 0.0f }, { Osc2Wave, 0.33f }, { Osc1Pitch, 0.4286f }, { Osc2Pitch, 0.4286f }, { PitchEnv, 0.66f },
                                      { PitchDecay, 0.18f }, { AmpAttack, 0.0f }, { AmpDecay, 0.35f }, { AmpSustain, 0.0f }, { AmpRelease, 0.3f },
                                      { ReverbMix, 0.45f }, { DelayMix, 0.3f } }),
        make("Plucks", "Bramble Harp", { { Osc1Wave, 0.5f }, { Osc2Wave, 0.66f }, { Osc1Pitch, 0.4286f }, { Osc2Pitch, 0.7143f }, { Osc2Level, 0.25f },
                                         { Cutoff, 0.42f }, { FilterEnv, 0.8f }, { ModDecay, 0.45f }, { AmpAttack, 0.0f }, { AmpDecay, 0.6f },
                                         { AmpSustain, 0.0f }, { AmpRelease, 0.55f }, { Chorus, 0.4f }, { ReverbMix, 0.4f } }),

        make("Bass", "Root Bass", { { Osc1Wave, 0.66f }, { Osc2Wave, 1.0f }, { Osc1Pitch, 0.2143f }, { Osc2Pitch, 0.2143f }, { SubLevel, 0.7f },
                                    { Cutoff, 0.38f }, { Resonance, 0.25f }, { FilterEnv, 0.72f }, { ModDecay, 0.35f }, { Drive, 0.35f },
                                    { AmpAttack, 0.0f }, { AmpSustain, 0.8f }, { AmpRelease, 0.15f }, { ReverbMix, 0.0f }, { Spread, 0.0f } }),
        make("Bass", "Tuber Sub", { { Osc1Wave, 0.0f }, { Osc2Level, 0.0f }, { Osc1Pitch, 0.2143f }, { SubLevel, 0.4f }, { Fold, 0.2f },
                                    { Drive, 0.3f }, { AmpAttack, 0.02f }, { AmpSustain, 0.9f }, { AmpRelease, 0.2f }, { ReverbMix, 0.0f },
                                    { Spread, 0.0f }, { PitchEnv, 0.62f }, { PitchDecay, 0.2f } }),
        make("Bass", "Fungus Growl", { { Osc1Wave, 0.8f }, { Osc2Wave, 0.66f }, { Osc1Pitch, 0.2143f }, { Osc2Pitch, 0.2143f }, { Detune, 0.35f },
                                       { FmAmount, 0.3f }, { Cutoff, 0.4f }, { Resonance, 0.55f }, { Drive, 0.55f }, { LfoRate, 0.55f },
                                       { LfoFilter, 0.55f }, { AmpSustain, 0.9f }, { AmpRelease, 0.18f }, { ReverbMix, 0.0f }, { Spread, 0.1f } }),

        make("Leads", "Vine Lead", { { Osc1Wave, 0.66f }, { Osc2Wave, 0.66f }, { Osc1Pitch, 0.4286f }, { Osc2Pitch, 0.4286f }, { Detune, 0.4f },
                                     { Cutoff, 0.68f }, { Resonance, 0.3f }, { Vibrato, 0.3f }, { LfoRate, 0.6f }, { AmpSustain, 0.85f },
                                     { DelayMix, 0.4f }, { DelayTime, 0.6f }, { ReverbMix, 0.3f } }),
        make("Leads", "Square Petal", { { Osc1Wave, 1.0f }, { Osc2Wave, 0.33f }, { Osc1Pitch, 0.4286f }, { Osc2Pitch, 0.7857f }, { Osc2Level, 0.3f },
                                        { Cutoff, 0.6f }, { FilterEnv, 0.62f }, { ModDecay, 0.5f }, { AmpSustain, 0.8f }, { Chorus, 0.3f },
                                        { DelayMix, 0.3f } }),

        make("Textures", "Wind in Reeds", { { Osc1Wave, 0.0f }, { Osc2Level, 0.0f }, { NoiseLevel, 0.85f }, { NoiseColour, 0.7f }, { Osc1Pitch, 0.4286f },
                                            { FilterType, 0.5f }, { Cutoff, 0.62f }, { Resonance, 0.75f }, { KeyTrack, 1.0f }, { LfoRate, 0.2f },
                                            { LfoShape, 0.9f }, { LfoFilter, 0.4f }, { AmpAttack, 0.55f }, { AmpRelease, 0.65f }, { ReverbMix, 0.6f },
                                            { ReverbSize, 0.85f } }),
        make("Textures", "Underground Hum", { { Osc1Wave, 0.4f }, { Osc2Wave, 0.9f }, { Osc1Pitch, 0.0f }, { Osc2Pitch, 0.2143f }, { Fold, 0.45f },
                                              { Cutoff, 0.4f }, { Resonance, 0.5f }, { LfoRate, 0.1f }, { LfoFilter, 0.45f }, { LfoFm, 0.3f },
                                              { FmAmount, 0.2f }, { AmpAttack, 0.5f }, { AmpRelease, 0.65f }, { ReverbMix, 0.5f } }),

        make("Percussion", "Seed Kick", { { Osc1Wave, 0.0f }, { Osc2Level, 0.0f }, { Osc1Pitch, 0.2143f }, { PitchEnv, 0.78f }, { PitchDecay, 0.25f },
                                          { AmpAttack, 0.0f }, { AmpDecay, 0.4f }, { AmpSustain, 0.0f }, { AmpRelease, 0.25f }, { Drive, 0.4f },
                                          { ReverbMix, 0.0f }, { Spread, 0.0f } }),
        make("Percussion", "Twig Snap", { { Osc1Wave, 0.33f }, { Osc2Level, 0.3f }, { NoiseLevel, 0.95f }, { NoiseColour, 0.8f }, { Osc1Pitch, 0.4286f },
                                          { PitchEnv, 0.7f }, { PitchDecay, 0.12f }, { FilterType, 0.6f }, { Cutoff, 0.68f }, { Resonance, 0.45f }, { Drive, 0.5f }, { AmpAttack, 0.0f },
                                          { AmpDecay, 0.3f }, { AmpSustain, 0.0f }, { AmpRelease, 0.22f }, { ReverbMix, 0.25f } }),

        make("Atonal", "Metal Spores", { { Osc1Wave, 0.0f }, { Osc2Wave, 0.0f }, { Osc1Pitch, 0.5f }, { Osc2Pitch, 0.731f }, { Osc2Level, 0.1f },
                                         { FmAmount, 0.55f }, { FmEnv, 0.7f }, { ModDecay, 0.55f }, { AmpAttack, 0.0f }, { AmpDecay, 0.65f },
                                         { AmpSustain, 0.0f }, { AmpRelease, 0.6f }, { ReverbMix, 0.45f } }, false),
        make("Atonal", "Insect Choir", { { Osc1Wave, 0.66f }, { Osc2Wave, 1.0f }, { Osc1Pitch, 0.62f }, { Osc2Pitch, 0.41f }, { FmAmount, 0.4f },
                                         { LfoRate, 0.75f }, { LfoShape, 0.9f }, { LfoFm, 0.5f }, { LfoAmp, 0.5f }, { FilterType, 0.5f },
                                         { Cutoff, 0.7f }, { Resonance, 0.6f }, { AmpAttack, 0.3f }, { ReverbMix, 0.5f }, { Spread, 0.9f } }, false),
    };
    return presets;
}
} // namespace seed
