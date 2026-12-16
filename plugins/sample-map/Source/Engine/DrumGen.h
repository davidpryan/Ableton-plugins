#pragma once
// Procedural drum-hit generator: makes new one-shots by category from a seed, plus variations.
// It is a parametric synthesizer driven by randomised, category-shaped settings, not a trained model.
#include "Features.h"
#include "Sample.h"
#include <cstdint>
#include <string>

namespace sm
{
struct GenParams
{
    // All 0..1. Each category maps them to its own ranges.
    float pitch = 0.5f;     // fundamental / body pitch
    float sweep = 0.5f;     // pitch-envelope depth
    float sweepTime = 0.5f; // pitch-envelope speed
    float decay = 0.5f;     // body decay
    float noise = 0.5f;     // noise amount
    float tone = 0.5f;      // noise / metal brightness
    float snap = 0.5f;      // click transient
    float drive = 0.2f;     // saturation
    float metal = 0.5f;     // inharmonic content (hats, cymbals, perc)
    float width = 0.2f;     // stereo spread of the noise part
};

struct GenSpec
{
    Category category = Category::Kick;
    uint32_t seed = 1;
    // Overrides on top of the seeded settings, -1 = keep the seeded value.
    float pitch = -1, decay = -1, tone = -1, noise = -1, drive = -1;
};

class DrumGen
{
public:
    // Settings for a category and seed (deterministic).
    static GenParams paramsFor(Category c, uint32_t seed);
    static GenParams paramsFor(const GenSpec& spec);
    // A variation: each setting moves by up to `amount` (0..1) around the base.
    static GenParams vary(const GenParams& base, float amount, uint32_t seed);
    // Rough settings that imitate an analysed sample (for "variations of this sample").
    static GenParams fitTo(Category c, const Features& f);
    static SampleData render(Category c, const GenParams& p, double sampleRate = 48000.0, uint32_t noiseSeed = 1);
    static SampleData render(const GenSpec& spec, double sampleRate = 48000.0);
    static std::string describe(const GenSpec& spec);
};
} // namespace sm
