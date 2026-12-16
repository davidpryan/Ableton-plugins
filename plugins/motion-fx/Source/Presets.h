#pragma once
#include <array>
#include <utility>
#include <vector>

namespace motionfx
{
// A preset lists only the parameters it changes; everything else is reset to its default first.
// Choice parameters are given as their index; toggles as 0 or 1.
// shapes[k] is a point string (see Shape.h) or nullptr for the flat "no effect" shape.
struct Preset
{
    const char* name;
    const char* category;
    std::vector<std::pair<const char*, float>> values;
    std::array<const char*, 4> shapes { nullptr, nullptr, nullptr, nullptr };
};

const std::vector<Preset>& factoryPresets();
}
