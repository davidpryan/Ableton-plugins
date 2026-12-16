#pragma once
#include <string>
#include <vector>

namespace sm
{
// An audio sample held in memory (stereo; mono files are duplicated into both channels).
struct SampleData
{
    std::vector<float> left, right;
    double sampleRate = 48000.0;
    std::string name;
    int frames() const { return (int) left.size(); }
};

enum class Category : int
{
    Kick = 0, Snare, Clap, ClosedHat, OpenHat, Cymbal, Tom, Perc, Bass808, Other, Count
};
constexpr int kNumCategories = (int) Category::Count;

inline const char* categoryName(Category c)
{
    static const char* n[] = { "Kick", "Snare", "Clap", "Closed hat", "Open hat", "Cymbal", "Tom", "Perc", "808", "Other" };
    const int i = (int) c;
    return (i >= 0 && i < kNumCategories) ? n[i] : "Other";
}
inline const char* categoryKey(Category c)
{
    static const char* n[] = { "kick", "snare", "clap", "hat", "openhat", "cymbal", "tom", "perc", "808", "other" };
    const int i = (int) c;
    return (i >= 0 && i < kNumCategories) ? n[i] : "other";
}
inline Category categoryFromKey(const std::string& k)
{
    for (int i = 0; i < kNumCategories; ++i)
        if (k == categoryKey((Category) i)) return (Category) i;
    return Category::Other;
}
} // namespace sm
