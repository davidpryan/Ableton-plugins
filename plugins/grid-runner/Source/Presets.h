// Grid Runner factory and user presets. A preset = the 32 patterns plus the musical parameters.
#pragma once
#include <string>
#include <utility>
#include <vector>
#include "Engine/GridEngine.h"

namespace gr {
struct FactoryPreset {
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> params;   // real parameter values; others stay at default
    gr::Bank bank;
};
const std::vector<FactoryPreset>& factoryPresets();
}
