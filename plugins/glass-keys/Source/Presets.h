// Glass Keys - factory presets (plain data, no JUCE).
#pragma once
#include "DSP/Patch.h"
#include <string>
#include <vector>

namespace gk
{
struct Preset
{
    std::string name, category;
    Patch patch;
};
const std::vector<Preset>& factoryPresets();
} // namespace gk
