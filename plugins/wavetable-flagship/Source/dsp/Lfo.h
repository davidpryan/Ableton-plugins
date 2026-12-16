#pragma once

#include <juce_core/juce_core.h>
#include <juce_data_structures/juce_data_structures.h>
#include <array>
#include <vector>
#include <atomic>

namespace tessera
{

/**
    A drawable LFO / function-generator curve: breakpoints from x=0 to x=1, values 0..1,
    with a curve amount per segment. Rendered to a lookup table for the audio thread.
*/
struct LfoShape
{
    struct Point { float x, y, curve; };   // curve: -1..1 bend of the segment that starts at this point

    enum class Kind { Drawn, SampleAndHold, SmoothRandom };

    Kind kind = Kind::Drawn;
    std::vector<Point> points;             // sorted by x, first x == 0, last x == 1
    juce::String name { "Sine" };

    static constexpr int kTableSize = 1024;

    float evaluate (float x) const;        // message thread helper (slow, exact)
    void renderTable (float* table) const; // kTableSize + 1 values

    juce::ValueTree toValueTree() const;
    static LfoShape fromValueTree (const juce::ValueTree& v);

    // Presets
    static LfoShape sine();
    static LfoShape triangle();
    static LfoShape sawUp();
    static LfoShape sawDown();
    static LfoShape square();
    static LfoShape pulse (float width = 0.25f);
    static LfoShape rampUpExp();
    static LfoShape decayExp();
    static LfoShape steps (int numSteps, unsigned int seed);
    static LfoShape trianceGate();          // 1/16 gate pattern
    static LfoShape sampleAndHold();
    static LfoShape smoothRandom();
    static juce::StringArray presetNames();
    static LfoShape preset (int index);

    static float bend (float t, float curve) noexcept;   // shared curve function
};

/**
    The set of 8 LFO shape tables shared between message and audio threads.
    The message thread writes a shape; the audio thread picks up new tables at block start.
*/
class LfoShapeBank
{
public:
    static constexpr int kNumLfos = 8;

    LfoShapeBank();

    // message thread
    void setShape (int lfo, const LfoShape& shape);
    LfoShape getShape (int lfo) const;
    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& v);
    std::atomic<int> version { 0 };

    // audio thread: copies changed tables into the audio-side copy
    struct AudioTables
    {
        std::array<std::array<float, LfoShape::kTableSize + 1>, kNumLfos> table {};
        std::array<LfoShape::Kind, kNumLfos> kind {};
        int version = -1;
    };
    void updateAudioTables (AudioTables& t) const;

private:
    std::array<LfoShape, kNumLfos> shapes;
    AudioTables pending;
    mutable juce::SpinLock lock;
};

//==============================================================================
/** Per-voice (or global) LFO runtime state. */
struct LfoState
{
    double phase = 0.0;       // 0..1
    float value = 0.0f;       // current output 0..1
    float smoothed = 0.0f;
    float held = 0.0f, prevHeld = 0.0f;  // random modes
    float elapsed = 0.0f;     // seconds since trigger (delay / rise)
    bool finished = false;    // envelope mode one-shot
    juce::uint32 rng = 12345;

    void trigger (float startPhase, juce::uint32 seed) noexcept
    {
        phase = startPhase; elapsed = 0.0f; finished = false; rng = seed * 1664525u + 1013904223u;
        held = nextRandom(); prevHeld = held;
    }
    float nextRandom() noexcept { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) / 16777216.0f; }
};

} // namespace tessera
