// Factory presets. A preset is a list of "id=value" assignments applied on top of the init patch.
#pragma once
#include <string>
#include <vector>

namespace va
{
struct Preset
{
    std::string name, category, spec;
};

const std::vector<Preset>& presets();
std::vector<float> presetValues(const Preset& p);                 // full parameter array for a preset
std::vector<float> parseSpec(const std::string& spec, std::vector<float> base); // apply "id=value" assignments
std::vector<std::string> presetCategories();
} // namespace va
