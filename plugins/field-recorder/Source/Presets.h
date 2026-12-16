#pragma once
#include <string>
#include <vector>
#include "Engine/Params.h"

namespace fr
{
struct FactoryPreset
{
    const char* name;
    const char* category;
    const char* spec;   // "id=value id=value ..." applied on top of the init patch (all four layers off)
};

const std::vector<FactoryPreset>& getFactoryPresets();

// Writes kNumParams values: defaults, layers off, then the spec's overrides. Returns false on an unknown id.
bool applyPresetSpec (const char* spec, float* values);
void initValues (float* values);
} // namespace fr
