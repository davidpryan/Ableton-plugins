#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "Params.h"

namespace mist
{
using ValueList = std::vector<std::pair<const char*, float>>;   // param ID -> REAL value (choice = index, bool = 0/1)

/** Four corner snapshots (A top-left, B top-right, C bottom-left, D bottom-right) for the XY morph pad.
    Each corner holds a normalised (0..1) value for every morphable float parameter, indexed by ParamDef index.
    The audio thread reads these atomics, the message thread writes them. */
class MorphState
{
public:
    explicit MorphState (juce::AudioProcessorValueTreeState& s);

    /** Bilinear blend. x: 0 = left, 1 = right. y: 0 = bottom, 1 = top. Result is a normalised value. */
    float blend (int def, float x, float y) const noexcept
    {
        const float a = c[0][(size_t) def].load (std::memory_order_relaxed), b = c[1][(size_t) def].load (std::memory_order_relaxed);
        const float cc = c[2][(size_t) def].load (std::memory_order_relaxed), d = c[3][(size_t) def].load (std::memory_order_relaxed);
        const float top = a + (b - a) * x, bot = cc + (d - cc) * x;
        return bot + (top - bot) * y;
    }

    void captureCorner (int corner);                         // copy current knob values into one corner
    void captureAll();                                       // copy current knob values into all four
    void applyOverrides (int corner, const ValueList& real); // set listed params (real values) in one corner

    juce::ValueTree toValueTree() const;                     // real values, keyed by param ID
    void fromValueTree (const juce::ValueTree& t);           // tolerant of missing / unknown entries; falls back to knobs

private:
    juce::AudioProcessorValueTreeState& apvts;
    std::array<std::array<std::atomic<float>, kMaxDefs>, 4> c;
};
}
