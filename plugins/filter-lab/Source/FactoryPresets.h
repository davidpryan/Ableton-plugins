#pragma once
#include <initializer_list>
#include <utility>
#include <vector>

namespace filterlab
{
// A preset is a list of (parameter id, value) overrides. Everything not listed resets to
// the parameter default first, so presets never inherit leftovers from the previous one.
// Choice parameters take their index: mode 0 LP, 1 HP, 2 BP, 3 Notch, 4 Peak; slope 0 = 12 dB, 1 = 24 dB;
// lfoShape 0 Sine, 1 Tri, 2 Saw, 3 Square, 4 S&H; lfoSync 0 Free, 1 Tempo; lfoDiv/seqDiv 0 1 bar, 1 1/2, 2 1/4,
// 3 1/8, 4 1/16, 5 1/8T, 6 1/16T, 7 1/32; voice 0 Off, 1 Radio, 2 Telephone, 3 Walkie-talkie, 4 Megaphone, 5 Tiny speaker.
struct FactoryPreset
{
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> values;
    std::vector<float> steps;      // empty = keep the default step pattern
};

inline const std::vector<FactoryPreset>& getFactoryPresets()
{
    static const std::vector<FactoryPreset> presets = {
        { "Init", "Utility", {}, {} },

        { "Warm Low-pass", "Static", { { "cutoff", 2500.f }, { "res", 0.2f } }, {} },
        { "Dark Room", "Static", { { "cutoff", 700.f }, { "res", 0.15f }, { "slope", 1.f } }, {} },
        { "Resonant Squeal", "Static", { { "cutoff", 1800.f }, { "res", 0.85f }, { "drive", 0.2f } }, {} },
        { "Thin Air", "Static", { { "mode", 1.f }, { "cutoff", 180.f }, { "res", 0.2f }, { "slope", 1.f } }, {} },
        { "Vocal Pocket", "Static", { { "mode", 2.f }, { "cutoff", 1400.f }, { "res", 0.3f }, { "mix", 0.6f } }, {} },
        { "Hollow Notch", "Static", { { "mode", 3.f }, { "cutoff", 900.f }, { "res", 0.75f }, { "slope", 1.f } }, {} },
        { "Presence Bell", "Static", { { "mode", 4.f }, { "cutoff", 3200.f }, { "res", 0.55f } }, {} },

        { "Auto Wah", "Envelope", { { "mode", 2.f }, { "cutoff", 400.f }, { "res", 0.65f }, { "envAmt", 0.6f }, { "envAttack", 3.f }, { "envRelease", 160.f }, { "envSens", 14.f } }, {} },
        { "Envelope Pluck", "Envelope", { { "cutoff", 250.f }, { "res", 0.5f }, { "envAmt", 0.75f }, { "envAttack", 1.f }, { "envRelease", 220.f }, { "envSens", 10.f }, { "slope", 1.f } }, {} },
        { "Bass Funk", "Envelope", { { "cutoff", 160.f }, { "res", 0.6f }, { "drive", 0.25f }, { "envAmt", 0.65f }, { "envAttack", 2.f }, { "envRelease", 110.f }, { "envSens", 16.f }, { "slope", 1.f } }, {} },
        { "Reverse Envelope", "Envelope", { { "cutoff", 6000.f }, { "res", 0.35f }, { "envAmt", -0.6f }, { "envAttack", 4.f }, { "envRelease", 300.f }, { "envSens", 12.f } }, {} },
        { "Drum Duck Filter", "Envelope", { { "mode", 1.f }, { "cutoff", 900.f }, { "res", 0.25f }, { "envAmt", -0.5f }, { "envAttack", 1.f }, { "envRelease", 90.f }, { "envSens", 20.f }, { "mix", 0.8f } }, {} },
        { "Talk Box Lite", "Envelope", { { "mode", 2.f }, { "cutoff", 600.f }, { "res", 0.8f }, { "envAmt", 0.5f }, { "envAttack", 8.f }, { "envRelease", 70.f }, { "envSens", 18.f }, { "drive", 0.3f } }, {} },

        { "Slow Sweep", "LFO", { { "cutoff", 900.f }, { "res", 0.55f }, { "lfoAmt", 0.45f }, { "lfoRate", 0.2f }, { "slope", 1.f } }, {} },
        { "Stereo Drift", "LFO", { { "cutoff", 1200.f }, { "res", 0.4f }, { "lfoAmt", 0.3f }, { "lfoRate", 0.35f }, { "lfoStereo", 1.f }, { "lfoShape", 1.f } }, {} },
        { "Triplet Wobble", "LFO", { { "cutoff", 300.f }, { "res", 0.6f }, { "drive", 0.3f }, { "lfoAmt", 0.5f }, { "lfoSync", 1.f }, { "lfoDiv", 5.f }, { "lfoShape", 1.f }, { "slope", 1.f } }, {} },
        { "Dubstep Wub", "LFO", { { "cutoff", 220.f }, { "res", 0.7f }, { "drive", 0.45f }, { "lfoAmt", 0.55f }, { "lfoSync", 1.f }, { "lfoDiv", 3.f }, { "lfoShape", 1.f }, { "slope", 1.f } }, {} },
        { "Random Walk", "LFO", { { "cutoff", 1500.f }, { "res", 0.5f }, { "lfoAmt", 0.5f }, { "lfoSync", 1.f }, { "lfoDiv", 4.f }, { "lfoShape", 4.f }, { "lfoStereo", 1.f } }, {} },
        { "Tremolo Gate", "LFO", { { "cutoff", 1200.f }, { "res", 0.2f }, { "lfoAmt", 0.9f }, { "lfoSync", 1.f }, { "lfoDiv", 3.f }, { "lfoShape", 3.f }, { "slope", 1.f } }, {} },

        { "Trance Gate", "Sequencer", { { "cutoff", 220.f }, { "res", 0.5f }, { "seqAmt", 0.75f }, { "seqDiv", 4.f }, { "seqSteps", 16.f }, { "seqGlide", 0.05f }, { "slope", 1.f } },
          { 1, 0, 0.6f, 0, 1, 0, 0.6f, 0, 1, 0, 0.6f, 0, 1, 0.3f, 0.6f, 0 } },
        { "Acid Steps", "Sequencer", { { "cutoff", 200.f }, { "res", 0.8f }, { "drive", 0.35f }, { "seqAmt", 0.65f }, { "seqDiv", 4.f }, { "seqSteps", 16.f }, { "seqGlide", 0.45f }, { "slope", 1.f } },
          { 0.9f, 0.2f, 0.5f, 0.2f, 1, 0.3f, 0.7f, 0.1f, 0.8f, 0.2f, 0.4f, 0.9f, 0.6f, 0.2f, 1, 0.3f } },
        { "Eighth Pulse", "Sequencer", { { "cutoff", 300.f }, { "res", 0.4f }, { "seqAmt", 0.7f }, { "seqDiv", 3.f }, { "seqSteps", 8.f }, { "seqGlide", 0.2f } },
          { 1, 0.15f, 0.7f, 0.15f, 1, 0.15f, 0.7f, 0.4f } },
        { "Staircase", "Sequencer", { { "cutoff", 180.f }, { "res", 0.45f }, { "seqAmt", 0.8f }, { "seqDiv", 3.f }, { "seqSteps", 8.f }, { "seqGlide", 0.0f }, { "slope", 1.f } },
          { 0.0f, 0.14f, 0.28f, 0.42f, 0.57f, 0.71f, 0.85f, 1.f } },
        { "Half-time Bounce", "Sequencer", { { "mode", 2.f }, { "cutoff", 350.f }, { "res", 0.6f }, { "seqAmt", 0.7f }, { "seqDiv", 2.f }, { "seqSteps", 4.f }, { "seqGlide", 0.6f } },
          { 1, 0.2f, 0.65f, 0.1f } },
        { "Triplet Rolls", "Sequencer", { { "cutoff", 250.f }, { "res", 0.55f }, { "seqAmt", 0.65f }, { "seqDiv", 5.f }, { "seqSteps", 12.f }, { "seqGlide", 0.15f } },
          { 1, 0.3f, 0.5f, 0.9f, 0.3f, 0.5f, 0.8f, 0.2f, 0.5f, 1, 0.3f, 0.6f } },

        { "AM Radio", "Voices", { { "cutoff", 20000.f }, { "voice", 1.f }, { "res", 0.0f } }, {} },
        { "Old Telephone", "Voices", { { "cutoff", 20000.f }, { "voice", 2.f }, { "res", 0.0f } }, {} },
        { "Walkie-Talkie", "Voices", { { "cutoff", 20000.f }, { "voice", 3.f }, { "res", 0.0f } }, {} },
        { "Megaphone", "Voices", { { "cutoff", 20000.f }, { "voice", 4.f }, { "res", 0.0f } }, {} },
        { "Tiny Speaker", "Voices", { { "cutoff", 20000.f }, { "voice", 5.f }, { "res", 0.0f } }, {} },
        { "Radio Tuning", "Voices", { { "mode", 2.f }, { "cutoff", 1800.f }, { "res", 0.55f }, { "lfoAmt", 0.35f }, { "lfoRate", 0.18f }, { "lfoShape", 4.f }, { "voice", 1.f }, { "voiceAmt", 0.85f } }, {} },
        { "Phone Call Intro", "Voices", { { "cutoff", 20000.f }, { "voice", 2.f }, { "envAmt", 0.f }, { "voiceAmt", 1.f }, { "mix", 1.f }, { "lfoAmt", 0.f } }, {} },
        { "Sweep to Phone", "Voices", { { "mode", 0.f }, { "cutoff", 900.f }, { "res", 0.3f }, { "lfoAmt", 0.4f }, { "lfoRate", 0.1f }, { "voice", 2.f }, { "voiceAmt", 0.6f } }, {} },
        { "Breakdown Muffle", "Voices", { { "cutoff", 450.f }, { "res", 0.2f }, { "slope", 1.f }, { "voice", 5.f }, { "voiceAmt", 0.4f } }, {} },
    };
    return presets;
}
} // namespace filterlab
