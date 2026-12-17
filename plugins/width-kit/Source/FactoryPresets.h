#pragma once
#include <vector>

namespace widthkit
{
// widener: 0 Off, 1 Micro-pitch, 2 Haas. haasSide: 0 delays left, 1 delays right.
struct FactoryPreset
{
    const char* name; const char* category;
    int widener; float amount, detune, haasMs; int haasSide;
    float midDb, sideDb, wLo, wMid, wHi, xLo, xHi, monoBelow, output;
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
        { "Init", "Utility", 0, 0.5f, 8.f, 12.f, 1, 0.f, 0.f, 1.f, 1.f, 1.f, 200.f, 3000.f, 0.f, 0.f },
        // Micro-pitch
        { "Subtle Micro-Pitch", "Micro-Pitch", 1, 0.45f, 5.f, 12.f, 1, 0.f, 0.f, 1.f, 1.f, 1.f, 200.f, 3000.f, 120.f, 0.f },
        { "Vocal Widener", "Micro-Pitch", 1, 0.35f, 7.f, 12.f, 1, 0.f, 0.f, 1.f, 1.f, 1.1f, 250.f, 3500.f, 150.f, 0.f },
        { "Wide Guitar Double", "Micro-Pitch", 1, 0.6f, 11.f, 12.f, 1, 0.f, 0.f, 1.f, 1.2f, 1.2f, 200.f, 3000.f, 130.f, -1.f },
        { "Pad Spread", "Micro-Pitch", 1, 0.7f, 14.f, 12.f, 1, -1.f, 1.5f, 1.f, 1.3f, 1.4f, 180.f, 2500.f, 140.f, -1.5f },
        { "Mono Synth To Stereo", "Micro-Pitch", 1, 1.f, 9.f, 12.f, 1, 0.f, 0.f, 0.8f, 1.2f, 1.3f, 200.f, 3000.f, 160.f, -1.f },
        { "Huge Detune", "Micro-Pitch", 1, 0.85f, 22.f, 12.f, 1, 0.f, 0.f, 1.f, 1.3f, 1.5f, 200.f, 3000.f, 150.f, -2.f },
        // Haas
        { "Haas Classic", "Haas", 2, 0.8f, 8.f, 12.f, 1, 0.f, 0.f, 1.f, 1.f, 1.f, 200.f, 3000.f, 0.f, 0.f },
        { "Haas Tight", "Haas", 2, 0.7f, 8.f, 6.f, 1, 0.f, 0.f, 1.f, 1.f, 1.f, 200.f, 3000.f, 100.f, 0.f },
        { "Haas Left Lean", "Haas", 2, 0.8f, 8.f, 16.f, 0, 0.f, 0.f, 1.f, 1.f, 1.f, 200.f, 3000.f, 100.f, 0.f },
        { "Haas Room", "Haas", 2, 0.6f, 8.f, 24.f, 1, 0.f, -1.f, 1.f, 1.f, 1.f, 200.f, 3000.f, 0.f, 0.f },
        { "Haas And Mono Bass", "Haas", 2, 0.75f, 8.f, 14.f, 1, 0.f, 0.f, 1.f, 1.f, 1.f, 200.f, 3000.f, 140.f, 0.f },
        // Mid / side
        { "More Mid", "Mid/Side", 0, 0.5f, 8.f, 12.f, 1, 2.f, -1.f, 1.f, 1.f, 1.f, 200.f, 3000.f, 0.f, 0.f },
        { "More Side", "Mid/Side", 0, 0.5f, 8.f, 12.f, 1, -1.5f, 3.f, 1.f, 1.f, 1.f, 200.f, 3000.f, 0.f, -1.f },
        { "Side Lift", "Mid/Side", 0, 0.5f, 8.f, 12.f, 1, 0.f, 4.5f, 1.f, 1.f, 1.f, 200.f, 3000.f, 120.f, -2.f },
        { "Center Focus", "Mid/Side", 0, 0.5f, 8.f, 12.f, 1, 3.f, -4.f, 1.f, 1.f, 1.f, 200.f, 3000.f, 0.f, -1.f },
        { "Karaoke Dip", "Mid/Side", 0, 0.5f, 8.f, 12.f, 1, -9.f, 2.f, 1.f, 1.f, 1.f, 200.f, 3000.f, 0.f, 0.f },
        // Imager
        { "Open Top", "Imager", 0, 0.5f, 8.f, 12.f, 1, 0.f, 0.f, 0.f, 1.f, 1.6f, 200.f, 3500.f, 0.f, 0.f },
        { "Gentle Master Width", "Imager", 0, 0.5f, 8.f, 12.f, 1, 0.f, 0.f, 0.85f, 1.15f, 1.3f, 200.f, 3500.f, 100.f, -0.5f },
        { "Narrow Low Wide High", "Imager", 0, 0.5f, 8.f, 12.f, 1, 0.f, 0.f, 0.f, 1.f, 1.8f, 250.f, 5000.f, 0.f, -1.f },
        { "Tighten Mids", "Imager", 0, 0.5f, 8.f, 12.f, 1, 0.f, 0.f, 1.f, 0.6f, 1.2f, 300.f, 4000.f, 0.f, 0.f },
        { "Wide Mids Only", "Imager", 0, 0.5f, 8.f, 12.f, 1, 0.f, 0.f, 0.5f, 1.6f, 1.0f, 300.f, 4000.f, 0.f, -1.f },
        { "Full Stereo Spread", "Imager", 0, 0.5f, 8.f, 12.f, 1, 0.f, 0.f, 1.2f, 1.5f, 1.8f, 200.f, 3000.f, 0.f, -2.f },
        // Mono-below / utility
        { "Club Low End", "Bass", 0, 0.5f, 8.f, 12.f, 1, 0.f, 0.f, 0.f, 1.f, 1.f, 150.f, 3000.f, 150.f, 0.f },
        { "Mono Below 100", "Bass", 0, 0.5f, 8.f, 12.f, 1, 0.f, 0.f, 1.f, 1.f, 1.f, 200.f, 3000.f, 100.f, 0.f },
        { "Vinyl Safe", "Bass", 0, 0.5f, 8.f, 12.f, 1, 0.f, -1.f, 1.f, 1.f, 1.f, 200.f, 3000.f, 250.f, 0.f },
        { "Mono Check", "Utility", 0, 0.5f, 8.f, 12.f, 1, 0.f, 0.f, 1.f, 1.f, 1.f, 200.f, 3000.f, 0.f, 0.f },
        { "Full Chain Master", "Chains", 1, 0.25f, 4.f, 12.f, 1, 0.f, 1.f, 0.9f, 1.1f, 1.25f, 200.f, 3500.f, 120.f, -0.5f },
        { "Full Chain Synth Bus", "Chains", 1, 0.55f, 10.f, 12.f, 1, -1.f, 2.f, 0.7f, 1.3f, 1.5f, 200.f, 3000.f, 140.f, -1.5f },
    };
    return presets;
}
}
