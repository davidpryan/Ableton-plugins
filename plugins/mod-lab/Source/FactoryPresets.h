#pragma once
#include <vector>

namespace modlab
{
// mode: 0 Chorus, 1 Ensemble, 2 Flanger, 3 Phaser, 4 Dimension, 5 Disperser.
// rate 0.02..10 Hz, depth 0..1, delay 0.1..30 ms, freq 80..8000 Hz, feedback -0.95..0.95,
// stages 2..32, stereo 0..1, tone 0..1, mix 0..1, output -24..12 dB.
struct FactoryPreset { const char* name; const char* category; int mode; float rate, depth, delay, freq, feedback; int stages; float stereo, tone, mix, output; };

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
        { "Init", "Utility", 0, 0.6f, 0.5f, 12f, 800f, 0f, 6, 0.5f, 0.8f, 0.5f, 0f },
        { "Classic Chorus", "Chorus", 0, 0.8f, 0.45f, 14f, 800f, 0f, 6, 0.6f, 0.75f, 0.5f, 0f },
        { "Juno Wide", "Chorus", 0, 0.5f, 0.5f, 10f, 800f, 0f, 6, 1.0f, 0.6f, 0.55f, -1f },
        { "Slow Shimmer", "Chorus", 0, 0.25f, 0.6f, 18f, 800f, 0f, 6, 0.8f, 0.8f, 0.5f, 0f },
        { "Tight Double", "Chorus", 0, 1.2f, 0.15f, 22f, 800f, 0f, 6, 0.3f, 0.9f, 0.4f, 0f },
        { "Vocal Thickener", "Chorus", 0, 0.7f, 0.25f, 20f, 800f, 0f, 6, 0.5f, 0.85f, 0.35f, 0f },
        { "Dark Tape Wobble", "Chorus", 0, 1.6f, 0.35f, 9f, 800f, 0.2f, 6, 0.4f, 0.25f, 0.6f, 0f },
        { "Seasick", "Chorus", 0, 0.35f, 0.95f, 16f, 800f, 0.3f, 6, 0.7f, 0.6f, 0.7f, -2f },
        { "String Machine", "Ensemble", 1, 0.45f, 0.6f, 11f, 800f, 0f, 6, 0.8f, 0.7f, 0.8f, -2f },
        { "Solina Wash", "Ensemble", 1, 0.3f, 0.75f, 13f, 800f, 0f, 6, 1.0f, 0.65f, 0.9f, -3f },
        { "Pad Silk", "Ensemble", 1, 0.2f, 0.5f, 15f, 800f, 0f, 6, 0.9f, 0.8f, 0.6f, -1f },
        { "Choir Spread", "Ensemble", 1, 0.55f, 0.65f, 17f, 800f, 0.1f, 6, 1.0f, 0.75f, 0.7f, -2f },
        { "Bright Ensemble", "Ensemble", 1, 0.65f, 0.45f, 9f, 800f, 0f, 6, 0.7f, 1.0f, 0.55f, -1f },
        { "Jet Sweep", "Flanger", 2, 0.12f, 0.9f, 3.5f, 800f, 0.7f, 6, 0.5f, 0.9f, 0.5f, 0f },
        { "Through-Zero Feel", "Flanger", 2, 0.2f, 1.0f, 2.2f, 800f, -0.6f, 6, 0.2f, 1.0f, 0.5f, 0f },
        { "Gentle Flange", "Flanger", 2, 0.3f, 0.5f, 4f, 800f, 0.35f, 6, 0.6f, 0.85f, 0.4f, 0f },
        { "Metallic Ring", "Flanger", 2, 0.08f, 0.3f, 1.2f, 800f, 0.9f, 6, 0.4f, 1.0f, 0.5f, -2f },
        { "Drum Bus Flange", "Flanger", 2, 0.15f, 0.7f, 5f, 800f, -0.45f, 6, 0.3f, 0.8f, 0.3f, 0f },
        { "Hollow Wide", "Flanger", 2, 0.4f, 0.6f, 6.5f, 800f, -0.8f, 6, 1.0f, 0.7f, 0.5f, -1f },
        { "Warm Phaser", "Phaser", 3, 0.3f, 0.5f, 12f, 600f, 0.3f, 4, 0.5f, 0.8f, 0.5f, 0f },
        { "Six Stage Swirl", "Phaser", 3, 0.5f, 0.6f, 12f, 900f, 0.55f, 6, 0.7f, 0.9f, 0.5f, 0f },
        { "Slow Sweep", "Phaser", 3, 0.1f, 0.8f, 12f, 700f, 0.5f, 8, 0.5f, 0.8f, 0.5f, 0f },
        { "Deep Notches", "Phaser", 3, 0.25f, 0.7f, 12f, 500f, 0.8f, 12, 0.6f, 0.8f, 0.55f, -1f },
        { "Fast Rotor", "Phaser", 3, 4.5f, 0.4f, 12f, 1000f, 0.4f, 4, 0.5f, 0.85f, 0.5f, 0f },
        { "Wide Stereo Phase", "Phaser", 3, 0.22f, 0.65f, 12f, 800f, 0.45f, 6, 1.0f, 0.8f, 0.5f, 0f },
        { "Dimension Classic", "Dimension", 4, 0.3f, 0.3f, 5f, 800f, 0f, 6, 0.5f, 0.8f, 0.5f, 0f },
        { "Dimension Wide", "Dimension", 4, 0.2f, 0.5f, 7f, 800f, 0f, 6, 1.0f, 0.8f, 0.6f, -1f },
        { "Synth Bass Width", "Dimension", 4, 0.15f, 0.2f, 4f, 800f, 0f, 6, 0.5f, 0.55f, 0.4f, 0f },
        { "Vocal Air", "Dimension", 4, 0.4f, 0.35f, 6f, 800f, 0f, 6, 0.7f, 1.0f, 0.35f, 0f },
        { "Disperser Snap", "Disperser", 5, 0.2f, 0f, 12f, 1000f, 0.2f, 12, 0.5f, 1.0f, 1.0f, 0f },
        { "Kick Smear", "Disperser", 5, 0.2f, 0f, 12f, 150f, 0.3f, 24, 0.5f, 1.0f, 1.0f, 0f },
        { "Laser Drop", "Disperser", 5, 0.2f, 0f, 12f, 2500f, 0.5f, 32, 0.5f, 1.0f, 1.0f, -1f },
        { "Moving Smear", "Disperser", 5, 0.15f, 0.5f, 12f, 800f, 0.4f, 16, 0.8f, 0.9f, 1.0f, -1f },
    };
    return presets;
}
} // namespace modlab
