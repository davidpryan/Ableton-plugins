#pragma once
// Factory kits: eight generated sounds plus a pattern, so every preset plays without any sample library.
#include "Engine/DrumGen.h"
#include "Engine/PadEngine.h"
#include <array>
#include <string>
#include <vector>

namespace sm
{
struct FactoryKit
{
    std::string name;
    std::array<GenSpec, kNumPads> pads;
    std::array<std::string, kNumPads> lanes; // pattern strings, see Pattern::setLane
    std::array<float, kNumPads> tune {}, decay {}, levelDb {}, pan {}, filter {};
    int length = 16;
    float swing = 0.0f;
    int rate = 1; // StepRate
};
const std::vector<FactoryKit>& factoryKits();
} // namespace sm
