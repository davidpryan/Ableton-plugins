// Factory presets: a chord set, a timeline and playback settings.
#pragma once
#include <utility>
#include <vector>
#include "Engine/Player.h"

namespace pp {
struct FactoryPreset {
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> params;   // real parameter values; others stay at default
    Bank bank;
};
const std::vector<FactoryPreset>& factoryPresets();
}
