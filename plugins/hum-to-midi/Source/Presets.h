// Hum to MIDI - factory presets (JUCE-free: parameter id -> value in the parameter's own units).
#pragma once
#include <string>
#include <utility>
#include <vector>

namespace hm {

struct Preset {
    std::string name;
    std::string description;
    std::vector<std::pair<std::string, float>> values;   // ids not listed keep their defaults
};

const std::vector<Preset>& factoryPresets();

} // namespace hm
