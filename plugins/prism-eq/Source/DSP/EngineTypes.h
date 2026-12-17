#pragma once
#include "BandDesign.h"
#include "Wave2.h"
#include <array>

namespace prism
{
constexpr int kSmartBands = 16;
constexpr int kMatchBands = 20;
constexpr int kSpacerBands = 32;
constexpr int kSlots = kBands + kSmartBands + kMatchBands;

inline double smartCenter (int i) { return 30.0 * std::pow (16000.0 / 30.0, i / (double) (kSmartBands - 1)); }
inline double matchCenter (int i) { return 25.0 * std::pow (18000.0 / 25.0, i / (double) (kMatchBands - 1)); }
constexpr double kSmartQ = 1.1;
constexpr double kMatchQ = 2.2;
inline double spacerCenter (int i) { return 20.0 * std::pow (1000.0, (i + 0.5) / kSpacerBands); }   // 20 Hz .. 20 kHz

enum PhaseMode { PhaseZero = 0, PhaseNatural = 1, PhaseLinLow = 2, PhaseLinMed = 3, PhaseLinHigh = 4, PhaseLinMax = 5 };
inline bool isLinear (int m) { return m >= PhaseLinLow; }
inline int linearTaps (int m)
{
    switch (m) { case PhaseLinLow: return 2048; case PhaseLinMed: return 4096; case PhaseLinHigh: return 8192; default: return 16384; }
}

struct SpacerParams
{
    bool on = false;
    float amount = 0.6f;        // 0..1 overall
    float depth = 18.f;         // max reduction dB
    float thr = -55.f;          // sidechain level (dB per band) where ducking begins
    float range = 30.f;         // dB above thr where full depth is reached
    float atk = 15.f, rel = 150.f;
    float scHp = 20.f, scLp = 20000.f;
    int target = 0;             // 0 stereo, 1 mid only, 2 side only (which part of the main signal gets ducked)
    int scMode = 0;             // 0 stereo sum, 1 mid, 2 side
    float band[kSpacerBands];
    SpacerParams() { for (auto& b : band) b = 1.f; }
};

struct EngineParams
{
    BandParams bands[kBands];
    int phase = PhaseZero;
    float outDb = 0.f;
    float scale = 1.f;          // EQ gain scale
    bool autoGain = false;
    int solo = -1;              // band index to audition, -1 none
    bool bypass = false;
    float smartGain[kSmartBands] {};
    float matchGain[kMatchBands] {};
    SpacerParams spacer;
    Wave2Params w2;
};

// Fill the BandParams of an internal curve-bank slot.
inline BandParams curveSlot (int idx)
{
    BandParams b; b.on = true; b.type = BandType::Bell;
    if (idx < kSmartBands) { b.freq = (float) smartCenter (idx); b.q = (float) kSmartQ; }
    else { b.freq = (float) matchCenter (idx - kSmartBands); b.q = (float) kMatchQ; }
    return b;
}
} // namespace prism
