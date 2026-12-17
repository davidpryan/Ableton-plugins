#pragma once

#include "params/Parameters.h"
#include <array>
#include <vector>

namespace tessera
{

//==============================================================================
enum class ModSource : int
{
    None = 0,
    Env1, Env2, Env3, Env4,
    Lfo1, Lfo2, Lfo3, Lfo4, Lfo5, Lfo6, Lfo7, Lfo8,
    Macro1, Macro2, Macro3, Macro4, Macro5, Macro6, Macro7, Macro8,
    Velocity, Note, ModWheel, PitchBend, Aftertouch, Slide, Random, Alternate, Expression, Sustain,
    // wave 2
    Random2, Random3, Lift, Gate, VoiceAge, Wander,
    Count
};

constexpr int kNumModSources = (int) ModSource::Count;

juce::String modSourceName (ModSource s);
juce::String modSourceShortName (ModSource s);   // e.g. "LFO 3", "ENV 2", "M1"
juce::Colour modSourceColour (ModSource s);
bool modSourceIsBipolarByNature (ModSource s);    // pitch bend, note
bool modSourceIsPerVoice (ModSource s);

//==============================================================================
struct ModSlot
{
    ModSource source = ModSource::None;
    ModSource aux = ModSource::None;   // multiplies the source when set (e.g. LFO depth on mod wheel)
    int dest = -1;                     // PID index, -1 = unassigned
    float amount = 0.0f;               // -1..1, in normalised parameter units
    bool bipolar = false;              // map a 0..1 source to -1..1
    float curve = 0.0f;                // -1..1, bends the source response (0 = linear)
    bool enabled = true;

    bool isActive() const noexcept { return enabled && source != ModSource::None && dest >= 0 && amount != 0.0f; }

    juce::ValueTree toValueTree() const;
    static ModSlot fromValueTree (const juce::ValueTree& v);
};

constexpr int kNumModSlots = 64;

/**
    The modulation matrix. Owned by the processor; edited on the message thread, read by
    the audio thread through a try-lock snapshot (never blocks audio).
*/
class ModMatrix
{
public:
    ModMatrix();

    // ---- message thread ----
    ModSlot getSlot (int i) const;
    void setSlot (int i, const ModSlot& s);
    void clearSlot (int i)                      { setSlot (i, {}); }
    void clearAll();

    /** Adds a route (or updates the amount of an existing identical source->dest route). Returns slot index or -1 if full. */
    int addRoute (ModSource src, PID dest, float amount, bool bipolar = false);
    void removeRoutesFor (PID dest, ModSource src);
    std::vector<int> findSlotsForDest (PID dest) const;
    int getNumUsedSlots() const;

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& v);

    /** Incremented on every change (UI polls this). */
    std::atomic<int> version { 0 };

    // ---- audio thread ----
    struct Route { int src, aux, dest; float amount, curve; bool bipolar; };
    /** Copies the active routes into `dest` if the matrix changed and the lock is free. Returns true if updated. */
    bool snapshot (std::vector<Route>& dest, int& lastVersion) const;

    static inline float shape (float x, float curve, bool bipolarIn) noexcept
    {
        if (curve == 0.0f) return x;
        // power curve applied to magnitude
        const float e = curve > 0.0f ? 1.0f + curve * 3.0f : 1.0f / (1.0f - curve * 3.0f);
        if (bipolarIn) return x < 0.0f ? -std::pow (-x, e) : std::pow (x, e);
        return std::pow (juce::jlimit (0.0f, 1.0f, x), e);
    }

private:
    std::array<ModSlot, kNumModSlots> slots;
    mutable juce::SpinLock lock;
};

} // namespace tessera
