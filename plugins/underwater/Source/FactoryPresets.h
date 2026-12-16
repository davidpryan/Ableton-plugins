#pragma once
#include <vector>

namespace uwp
{
// Ranges: depth 0..1, current 0.02..6 Hz, turbulence 0..1, wobble 0..1, resonance 0..1,
// tone 100..18000 Hz, width 0..1, mix 0..1, smear 0..1, output -24..12 dB.
struct FactoryPreset
{
    const char* name;
    const char* category;
    float depth, current, turbulence, wobble, resonance, tone, width, mix, smear, output;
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
    };
    return presets;
}
} // namespace uwp
