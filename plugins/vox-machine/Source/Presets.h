#pragma once
#include "Engine/Params.h"
#include <string>
#include <utility>
#include <vector>

namespace vm
{
struct FactoryPreset
{
    std::string name, bank;
    ParamValues values;
};

// Built once; the first preset is the plug-in's initial state.
const std::vector<FactoryPreset>& factoryPresets();
} // namespace vm
