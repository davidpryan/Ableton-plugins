// Factory presets. Pure C++ so the engine tests can load every one.
#pragma once
#include <string>
#include <utility>
#include <vector>
#include "Engine/Params.h"

namespace mma
{
struct Preset
{
    std::string name;
    std::string category;
    std::vector<std::pair<std::string, float>> values; // anything not listed uses the default
};

const std::vector<Preset>& factoryPresets();
std::vector<float> presetValues(const Preset& p); // full value vector, indexed like paramDefs()
} // namespace mma
