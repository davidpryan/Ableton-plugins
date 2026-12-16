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
        { "Init", "Utility", 0, 0.6f, 0.5f, 12.0f, 800.0f, 0.0f, 6, 0.5f, 0.8f, 0.5f, 0.0f },
        { "Classic Chorus", "Chorus", 0, 0.8f, 0.45f, 14.0f, 800.0f, 0.0f, 6, 0.6f, 0.75f, 0.5f, 0.0f },
        { "Juno Wide", "Chorus", 0, 0.5f, 0.5f, 10.0f, 800.0f, 0.0f, 6, 1.0f, 0.6f, 0.55f, -1.0f },
        { "Slow Shimmer", "Chorus", 0, 0.25f, 0.6f, 18.0f, 800.0f, 0.0f, 6, 0.8f, 0.8f, 0.5f, 0.0f },
        { "Tight Double", "Chorus", 0, 1.2f, 0.15f, 22.0f, 800.0f, 0.0f, 6, 0.3f, 0.9f, 0.4f, 0.0f },
        { "Vocal Thickener", "Chorus", 0, 0.7f, 0.25f, 20.0f, 800.0f, 0.0f, 6, 0.5f, 0.85f, 0.35f, 0.0f },
        { "Dark Tape Wobble", "Chorus", 0, 1.6f, 0.35f, 9.0f, 800.0f, 0.2f, 6, 0.4f, 0.25f, 0.6f, 0.0f },
        { "Seasick", "Chorus", 0, 0.35f, 0.95f, 16.0f, 800.0f, 0.3f, 6, 0.7f, 0.6f, 0.7f, -2.0f },
        { "String Machine", "Ensemble", 1, 0.45f, 0.6f, 11.0f, 800.0f, 0.0f, 6, 0.8f, 0.7f, 0.8f, -2.0f },
        { "Solina Wash", "Ensemble", 1, 0.3f, 0.75f, 13.0f, 800.0f, 0.0f, 6, 1.0f, 0.65f, 0.9f, -3.0f },
        { "Pad Silk", "Ensemble", 1, 0.2f, 0.5f, 15.0f, 800.0f, 0.0f, 6, 0.9f, 0.8f, 0.6f, -1.0f },
        { "Choir Spread", "Ensemble", 1, 0.55f, 0.65f, 17.0f, 800.0f, 0.1f, 6, 1.0f, 0.75f, 0.7f, -2.0f },
        { "Bright Ensemble", "Ensemble", 1, 0.65f, 0.45f, 9.0f, 800.0f, 0.0f, 6, 0.7f, 1.0f, 0.55f, -1.0f },
        { "Jet Sweep", "Flanger", 2, 0.12f, 0.9f, 3.5f, 800.0f, 0.7f, 6, 0.5f, 0.9f, 0.5f, 0.0f },
        { "Through-Zero Feel", "Flanger", 2, 0.2f, 1.0f, 2.2f, 800.0f, -0.6f, 6, 0.2f, 1.0f, 0.5f, 0.0f },
        { "Gentle Flange", "Flanger", 2, 0.3f, 0.5f, 4.0f, 800.0f, 0.35f, 6, 0.6f, 0.85f, 0.4f, 0.0f },
        { "Metallic Ring", "Flanger", 2, 0.08f, 0.3f, 1.2f, 800.0f, 0.9f, 6, 0.4f, 1.0f, 0.5f, -2.0f },
        { "Drum Bus Flange", "Flanger", 2, 0.15f, 0.7f, 5.0f, 800.0f, -0.45f, 6, 0.3f, 0.8f, 0.3f, 0.0f },
        { "Hollow Wide", "Flanger", 2, 0.4f, 0.6f, 6.5f, 800.0f, -0.8f, 6, 1.0f, 0.7f, 0.5f, -1.0f },
        { "Warm Phaser", "Phaser", 3, 0.3f, 0.5f, 12.0f, 600.0f, 0.3f, 4, 0.5f, 0.8f, 0.5f, 0.0f },
        { "Six Stage Swirl", "Phaser", 3, 0.5f, 0.6f, 12.0f, 900.0f, 0.55f, 6, 0.7f, 0.9f, 0.5f, 0.0f },
        { "Slow Sweep", "Phaser", 3, 0.1f, 0.8f, 12.0f, 700.0f, 0.5f, 8, 0.5f, 0.8f, 0.5f, 0.0f },
        { "Deep Notches", "Phaser", 3, 0.25f, 0.7f, 12.0f, 500.0f, 0.8f, 12, 0.6f, 0.8f, 0.55f, -1.0f },
        { "Fast Rotor", "Phaser", 3, 4.5f, 0.4f, 12.0f, 1000.0f, 0.4f, 4, 0.5f, 0.85f, 0.5f, 0.0f },
        { "Wide Stereo Phase", "Phaser", 3, 0.22f, 0.65f, 12.0f, 800.0f, 0.45f, 6, 1.0f, 0.8f, 0.5f, 0.0f },
        { "Dimension Classic", "Dimension", 4, 0.3f, 0.3f, 5.0f, 800.0f, 0.0f, 6, 0.5f, 0.8f, 0.5f, 0.0f },
        { "Dimension Wide", "Dimension", 4, 0.2f, 0.5f, 7.0f, 800.0f, 0.0f, 6, 1.0f, 0.8f, 0.6f, -1.0f },
        { "Synth Bass Width", "Dimension", 4, 0.15f, 0.2f, 4.0f, 800.0f, 0.0f, 6, 0.5f, 0.55f, 0.4f, 0.0f },
        { "Vocal Air", "Dimension", 4, 0.4f, 0.35f, 6.0f, 800.0f, 0.0f, 6, 0.7f, 1.0f, 0.35f, 0.0f },
        { "Disperser Snap", "Disperser", 5, 0.2f, 0.0f, 12.0f, 1000.0f, 0.2f, 12, 0.5f, 1.0f, 1.0f, 0.0f },
        { "Kick Smear", "Disperser", 5, 0.2f, 0.0f, 12.0f, 150.0f, 0.3f, 24, 0.5f, 1.0f, 1.0f, 0.0f },
        { "Laser Drop", "Disperser", 5, 0.2f, 0.0f, 12.0f, 2500.0f, 0.5f, 32, 0.5f, 1.0f, 1.0f, -1.0f },
        { "Moving Smear", "Disperser", 5, 0.15f, 0.5f, 12.0f, 800.0f, 0.4f, 16, 0.8f, 0.9f, 1.0f, -1.0f },
    };
    return presets;
}
} // namespace modlab
