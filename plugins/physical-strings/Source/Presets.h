// Factory presets. Pure C++.
#pragma once
#include <string>
#include <utility>
#include <vector>
#include "Engine/Params.h"

namespace ps
{
struct Preset
{
    std::string name, category;
    std::vector<std::pair<std::string, float>> values; // overrides on top of the defaults
};

const std::vector<Preset>& factoryPresets();
std::vector<float> presetValues(const Preset& p);
} // namespace ps
