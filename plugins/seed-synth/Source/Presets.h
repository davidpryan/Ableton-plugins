#pragma once
#include "Engine/Genome.h"
#include <string>
#include <vector>

namespace seed
{
struct FactoryPreset
{
    std::string category, name;
    Genome genome;
    bool tonal = true;
};
const std::vector<FactoryPreset>& factoryPresets();
} // namespace seed
