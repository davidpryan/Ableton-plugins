#pragma once
#include <utility>
#include <vector>

namespace lmpresets
{
// A preset lists only the parameters it changes; everything else is reset to its default first.
// Choice parameters are given as their index; toggles as 0 or 1.
struct Preset
{
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> values;
};

const std::vector<Preset>& factoryPresets();
}
