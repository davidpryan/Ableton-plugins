// Factory kits with their patterns. Every sound and pattern here was written for Kit Stepper.
#pragma once
#include <array>
#include "Engine/Pattern.h"

namespace ks
{
struct ChannelPreset
{
    int sound;            // built-in index
    float level = 0, pan = 0, pitch = 0, length = 100, tone = 0;
};

struct FactoryPreset
{
    const char* name;
    float swing;          // percent; any value above 0 turns shuffle on for its patterns
    int steps;
    int resolution;
    std::array<ChannelPreset, kChannels> channels;
    // Three patterns (A1 groove, A2 variation, A3 fill), one string per channel.
    // '.' rest, 's' soft, 'm' medium, 'x' hard, 'f' hard with flam, 'g' soft with flam.
    std::array<std::array<const char*, kChannels>, 3> patterns;
};

int numFactoryPresets();
const FactoryPreset& factoryPreset(int index);
Bank factoryBank(const FactoryPreset&);
} // namespace ks
