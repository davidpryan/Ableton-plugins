// What the drum voice (Voice.h, shared design with Drum Synth Lab) needs to know. Pure C++.
#pragma once

namespace dsl
{
// Voice models.
enum Model
{
    M_KICK, M_KICK808, M_KICK909, M_SNARE808, M_SNARE909, M_CLAP, M_HAT, M_TOM,
    M_RIM, M_COWBELL, M_CLAVE, M_LOGDRUM,
    kNumModels
};

// Base pitch of each model at Tune 0, in Hz.
inline float modelBaseHz(int m)
{
    static const float f[kNumModels] = { 50.f, 49.f, 56.f, 180.f, 190.f, 1100.f, 1.0f, 110.f, 1700.f, 540.f, 2500.f, 98.f };
    return m >= 0 && m < kNumModels ? f[m] : 50.f;
}

enum SlotParam
{
    S_MODEL, S_NOTE, S_TUNE, S_DECAY, S_PUNCH, S_SWEEP, S_TONE, S_CLICK, S_NOISE, S_DRIVE,
    S_LEVEL, S_PAN, S_CHOKE,
    kNumSlotParams
};

inline constexpr int slotParam(int slot, int p) { return slot * kNumSlotParams + p; }
} // namespace dsl
