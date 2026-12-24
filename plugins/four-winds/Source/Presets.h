// Four Winds factory presets. A preset = the four lines plus the musical global settings.
#pragma once
#include <vector>
#include "Engine/WindsEngine.h"

namespace fw {
struct FactoryPreset {
    const char* name;
    const char* category;
    Settings settings;
};
const std::vector<FactoryPreset>& factoryPresets();
}
