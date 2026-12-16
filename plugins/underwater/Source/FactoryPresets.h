#pragma once
#include <vector>

namespace uwp
{
// Ranges: depth 0..1, current 0.02..6 Hz, turbulence 0..1, wobble 0..1, resonance 0..1,
// tone 100..18000 Hz, width 0..1, mix 0..1, smear 0..1, output -24..12 dB,
// speed 0.5..1 (varispeed ratio), space 0..1, decay 0..1 (1..20 s), grit 0..1.
struct FactoryPreset
{
    const char* name;
    const char* category;
    float depth, current, turbulence, wobble, resonance, tone, width, mix, smear, output;
    // v1.1 (mode 0 = Classic, 1 = Slowed + Reverb, 2 = Witch-House Fog)
    int mode = 0; float speed = 0.85f, space = 0.5f, decay = 0.5f, grit = 0.3f;
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
        // Utility
        { "Init", "Utility", 0.6f, 0.3f, 0.4f, 0.4f, 0.25f, 3500.0f, 0.8f, 1.0f, 0.3f, 0.0f },
        // Ocean
        { "Shallow Reef", "Ocean", 0.35f, 0.4f, 0.3f, 0.25f, 0.2f, 6000.0f, 0.9f, 1.0f, 0.3f, 0.0f },
        { "Deep Dive", "Ocean", 0.9f, 0.15f, 0.5f, 0.5f, 0.3f, 1200.0f, 0.5f, 1.0f, 0.4f, 1.0f },
        { "Sunken Ship", "Ocean", 0.8f, 0.2f, 0.6f, 0.6f, 0.45f, 1800.0f, 0.6f, 1.0f, 0.5f, 0.0f },
        { "Kelp Forest", "Ocean", 0.55f, 0.5f, 0.5f, 0.45f, 0.25f, 3000.0f, 0.8f, 1.0f, 0.45f, 0.0f },
        { "Abyss", "Ocean", 1.0f, 0.08f, 0.4f, 0.35f, 0.2f, 700.0f, 0.3f, 1.0f, 0.35f, 2.0f },
        { "Tide Pool", "Ocean", 0.3f, 0.6f, 0.3f, 0.2f, 0.15f, 8000.0f, 1.0f, 0.8f, 0.2f, 0.0f },
        { "Coral Cathedral", "Ocean", 0.6f, 0.2f, 0.4f, 0.5f, 0.4f, 2500.0f, 1.0f, 1.0f, 0.6f, -1.0f },
        { "Mariana", "Ocean", 1.0f, 0.05f, 0.7f, 0.3f, 0.55f, 400.0f, 0.2f, 1.0f, 0.4f, 3.0f },
        // Vocal
        { "Submerged Vocal", "Vocal", 0.7f, 0.25f, 0.4f, 0.3f, 0.25f, 2200.0f, 0.7f, 1.0f, 0.4f, 0.0f },
        { "Drowned Choir", "Vocal", 0.8f, 0.18f, 0.5f, 0.5f, 0.2f, 1800.0f, 1.0f, 0.8f, 0.6f, -1.0f },
        { "Bubble Voice", "Vocal", 0.5f, 1.5f, 0.6f, 0.7f, 0.3f, 3500.0f, 0.6f, 0.9f, 0.3f, 0.0f },
        { "Pool Party", "Vocal", 0.4f, 0.8f, 0.4f, 0.4f, 0.2f, 4500.0f, 0.7f, 0.8f, 0.35f, 0.0f },
        { "Lifeguard Muffle", "Vocal", 0.6f, 0.3f, 0.2f, 0.1f, 0.2f, 1500.0f, 0.7f, 1.0f, 0.0f, 0.0f },
        // Drums
        { "Swimming Pool Drums", "Drums", 0.5f, 0.4f, 0.3f, 0.2f, 0.3f, 2500.0f, 0.9f, 0.7f, 0.15f, 0.0f },
        { "Sub Sink Kick", "Drums", 0.7f, 0.1f, 0.2f, 0.1f, 0.4f, 500.0f, 0.6f, 0.8f, 0.1f, 1.0f },
        { "Underwater Breaks", "Drums", 0.65f, 0.6f, 0.6f, 0.5f, 0.35f, 3000.0f, 0.9f, 0.8f, 0.3f, 0.0f },
        { "Hat Fog", "Drums", 0.45f, 0.5f, 0.5f, 0.3f, 0.2f, 5000.0f, 1.0f, 0.6f, 0.5f, 0.0f },
        // Pads & Keys
        { "Aquarium Pad", "Pads & Keys", 0.5f, 0.2f, 0.35f, 0.4f, 0.25f, 3500.0f, 0.9f, 1.0f, 0.5f, 0.0f },
        { "Submarine Keys", "Pads & Keys", 0.75f, 0.15f, 0.3f, 0.5f, 0.4f, 1600.0f, 0.7f, 1.0f, 0.35f, 0.0f },
        { "Lost Ocean Chords", "Pads & Keys", 0.6f, 0.12f, 0.5f, 0.7f, 0.3f, 2400.0f, 1.0f, 1.0f, 0.6f, -1.0f },
        { "Rising Tide", "Pads & Keys", 0.55f, 0.07f, 0.3f, 0.6f, 0.3f, 3000.0f, 1.0f, 1.0f, 0.4f, 0.0f },
        { "Moonlit Waves", "Pads & Keys", 0.4f, 0.1f, 0.25f, 0.8f, 0.2f, 5000.0f, 1.0f, 0.8f, 0.55f, 0.0f },
        { "Warm Bath", "Pads & Keys", 0.45f, 0.25f, 0.2f, 0.4f, 0.1f, 2200.0f, 0.8f, 1.0f, 0.3f, 0.0f },
        // Wobble & Tape
        { "Seasick", "Wobble & Tape", 0.6f, 0.6f, 0.7f, 1.0f, 0.2f, 3500.0f, 1.0f, 0.7f, 0.5f, 0.0f },
        { "Wavering Memory", "Wobble & Tape", 0.5f, 0.35f, 0.5f, 0.8f, 0.15f, 4000.0f, 0.8f, 0.9f, 0.3f, 0.0f },
        { "Warped Cassette", "Wobble & Tape", 0.4f, 0.9f, 0.5f, 0.9f, 0.1f, 5500.0f, 0.8f, 0.8f, 0.2f, 0.0f },
        { "Slow Drown", "Wobble & Tape", 1.0f, 0.05f, 0.3f, 0.6f, 0.5f, 900.0f, 0.5f, 1.0f, 0.4f, 2.0f },
        { "Deep Vibrato", "Wobble & Tape", 0.3f, 5.0f, 0.1f, 0.6f, 0.1f, 8000.0f, 0.8f, 0.6f, 0.0f, 0.0f },
        // Creative
        { "Resonant Whale", "Creative", 0.85f, 0.08f, 0.6f, 0.3f, 0.85f, 1100.0f, 0.4f, 0.9f, 0.3f, -2.0f },
        { "Sonar Ping", "Creative", 0.4f, 1.2f, 0.1f, 0.1f, 0.9f, 2800.0f, 0.5f, 0.8f, 0.0f, -2.0f },
        { "Underwater Cave", "Creative", 0.9f, 0.12f, 0.5f, 0.5f, 0.6f, 1000.0f, 1.0f, 1.0f, 0.7f, -1.0f },
        { "Filter Storm", "Creative", 0.8f, 2.5f, 1.0f, 0.5f, 0.5f, 3500.0f, 1.0f, 0.9f, 0.4f, -1.0f },
        { "Mono Murk", "Creative", 0.7f, 0.2f, 0.4f, 0.4f, 0.3f, 1400.0f, 0.0f, 1.0f, 0.3f, 0.0f },
        { "Glass Bottom", "Creative", 0.3f, 0.5f, 0.3f, 0.2f, 0.6f, 7000.0f, 1.0f, 1.0f, 0.5f, -1.0f },
        // Slowed + Reverb
        { "Slowed Night Drive", "Slowed + Reverb", 0.2f, 0.2f, 0.2f, 0.25f, 0.1f, 9000.0f, 0.9f, 1.0f, 0.2f, -1.0f, 1, 0.82f, 0.45f, 0.55f, 0.15f },
        { "Slowed 80%", "Slowed + Reverb", 0.1f, 0.15f, 0.1f, 0.15f, 0.1f, 12000.0f, 1.0f, 1.0f, 0.1f, -1.0f, 1, 0.80f, 0.4f, 0.5f, 0.1f },
        { "Slowed 70% Hall", "Slowed + Reverb", 0.15f, 0.12f, 0.15f, 0.2f, 0.1f, 10000.0f, 1.0f, 1.0f, 0.15f, -2.0f, 1, 0.70f, 0.6f, 0.65f, 0.15f },
        { "Slowed Bedroom Pop", "Slowed + Reverb", 0.1f, 0.25f, 0.2f, 0.3f, 0.05f, 11000.0f, 0.9f, 1.0f, 0.2f, -1.0f, 1, 0.88f, 0.35f, 0.4f, 0.1f },
        { "Slowed Vocal Cloud", "Slowed + Reverb", 0.15f, 0.18f, 0.2f, 0.2f, 0.1f, 8500.0f, 1.0f, 1.0f, 0.3f, -2.0f, 1, 0.78f, 0.55f, 0.6f, 0.1f },
        { "Slowed Dream Pop", "Slowed + Reverb", 0.25f, 0.1f, 0.3f, 0.35f, 0.1f, 7000.0f, 1.0f, 1.0f, 0.4f, -2.0f, 1, 0.75f, 0.65f, 0.7f, 0.2f },
        { "Slowed Sad Lo-Fi", "Slowed + Reverb", 0.35f, 0.3f, 0.3f, 0.45f, 0.1f, 5000.0f, 0.8f, 1.0f, 0.25f, -1.0f, 1, 0.84f, 0.4f, 0.45f, 0.4f },
        { "Slowed Half Time", "Slowed + Reverb", 0.1f, 0.1f, 0.1f, 0.1f, 0.1f, 12000.0f, 1.0f, 1.0f, 0.1f, 0.0f, 1, 0.50f, 0.3f, 0.4f, 0.1f },
        { "Slowed Tape Stop Lite", "Slowed + Reverb", 0.2f, 0.4f, 0.4f, 0.8f, 0.1f, 8000.0f, 0.9f, 1.0f, 0.3f, -1.0f, 1, 0.65f, 0.35f, 0.4f, 0.3f },
        { "Slowed Cathedral", "Slowed + Reverb", 0.2f, 0.1f, 0.2f, 0.25f, 0.15f, 6500.0f, 1.0f, 1.0f, 0.3f, -3.0f, 1, 0.80f, 0.8f, 0.85f, 0.15f },
        { "Slowed Wet Drums", "Slowed + Reverb", 0.1f, 0.2f, 0.2f, 0.1f, 0.1f, 9000.0f, 0.9f, 0.8f, 0.1f, -1.0f, 1, 0.85f, 0.4f, 0.4f, 0.3f },
        { "Slowed Dry Mix", "Slowed + Reverb", 0.1f, 0.2f, 0.2f, 0.2f, 0.1f, 12000.0f, 1.0f, 0.55f, 0.1f, 0.0f, 1, 0.85f, 0.45f, 0.5f, 0.1f },
        // Witch-House Fog
        { "Witch Fog", "Witch-House Fog", 0.55f, 0.1f, 0.4f, 0.4f, 0.2f, 3000.0f, 1.0f, 1.0f, 0.5f, -2.0f, 2, 0.72f, 0.7f, 0.7f, 0.5f },
        { "Black Mass", "Witch-House Fog", 0.75f, 0.08f, 0.4f, 0.5f, 0.3f, 1800.0f, 1.0f, 1.0f, 0.5f, -2.0f, 2, 0.62f, 0.8f, 0.8f, 0.7f },
        { "Graveyard Shift", "Witch-House Fog", 0.6f, 0.12f, 0.5f, 0.35f, 0.25f, 2400.0f, 0.9f, 1.0f, 0.4f, -2.0f, 2, 0.68f, 0.65f, 0.75f, 0.55f },
        { "Ritual Choir", "Witch-House Fog", 0.5f, 0.1f, 0.3f, 0.4f, 0.15f, 3200.0f, 1.0f, 1.0f, 0.6f, -3.0f, 2, 0.70f, 0.75f, 0.8f, 0.4f },
        { "Pallid Cathedral", "Witch-House Fog", 0.45f, 0.07f, 0.3f, 0.3f, 0.2f, 3800.0f, 1.0f, 1.0f, 0.5f, -3.0f, 2, 0.75f, 0.85f, 0.9f, 0.3f },
        { "Haze Over Drums", "Witch-House Fog", 0.5f, 0.2f, 0.4f, 0.2f, 0.25f, 3000.0f, 1.0f, 0.75f, 0.3f, -1.0f, 2, 0.70f, 0.6f, 0.6f, 0.6f },
        { "Crypt Bass", "Witch-House Fog", 0.85f, 0.06f, 0.3f, 0.3f, 0.35f, 900.0f, 0.6f, 1.0f, 0.3f, -1.0f, 2, 0.60f, 0.5f, 0.6f, 0.6f },
        { "Smoke Machine", "Witch-House Fog", 0.4f, 0.15f, 0.5f, 0.5f, 0.15f, 4500.0f, 1.0f, 0.85f, 0.6f, -2.0f, 2, 0.78f, 0.7f, 0.7f, 0.8f },
        { "Haunted Piano", "Witch-House Fog", 0.5f, 0.09f, 0.35f, 0.55f, 0.2f, 2800.0f, 1.0f, 1.0f, 0.45f, -2.0f, 2, 0.66f, 0.7f, 0.8f, 0.35f },
        { "Drowned Hymn", "Witch-House Fog", 0.8f, 0.05f, 0.4f, 0.45f, 0.35f, 1500.0f, 1.0f, 1.0f, 0.55f, -2.0f, 2, 0.58f, 0.85f, 0.9f, 0.5f },
        { "Occult Synth", "Witch-House Fog", 0.55f, 0.12f, 0.4f, 0.4f, 0.4f, 2600.0f, 1.0f, 1.0f, 0.4f, -2.0f, 2, 0.64f, 0.65f, 0.7f, 0.75f },
        { "Dead Air", "Witch-House Fog", 0.9f, 0.04f, 0.5f, 0.3f, 0.2f, 1100.0f, 1.0f, 1.0f, 0.6f, -2.0f, 2, 0.55f, 0.95f, 1.0f, 0.65f },
    };
    return presets;
}
} // namespace uwp
