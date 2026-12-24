// The built-in drum sounds: synthesised once into buffers, then played like any user sample. Pure C++.
#pragma once
#include <memory>
#include <vector>

namespace ks
{
// Audio a channel plays: a built-in sound or a user's file. Immutable once built.
struct Sample
{
    std::vector<float> left, right; // right is empty for mono
    double sampleRate = 48000.0;
    int length() const { return (int) left.size(); }
    bool stereo() const { return right.size() == left.size() && ! right.empty(); }
};
using SamplePtr = std::shared_ptr<const Sample>;

constexpr int kNumBuiltIns = 20;
const char* builtInName(int index);
SamplePtr renderBuiltIn(int index);
} // namespace ks
