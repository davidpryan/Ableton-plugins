#pragma once
#include <juce_core/juce_core.h>
#include <vector>
#include <string>
#include <utility>

namespace rb
{
struct FactoryPreset
{
    std::string name;
    std::string category;                                  // e.g. "Burial", "Tape", "Vinyl", "Crush", "Ambient", "Utility"
    std::vector<std::pair<std::string, float>> values;     // paramId -> REAL value (choice = index, bool = 0/1). Unlisted params use defaults.
};
const std::vector<FactoryPreset>& getFactoryPresets();     // defined in FactoryPresets.cpp
}
