#pragma once

#include "params/Parameters.h"
#include <functional>

namespace tessera::growl
{

/**
    Growl macros: ready-made macro assignments for bass growls, screeches and rattles.
    A style is a set of modulation routes driven by one macro knob (spectral warp amounts, wavetable
    position, filter morph and resonance, distortion drive, LFO speed). They are used by the factory
    presets and by the "Growl" menu on the Macros tab.
*/
struct Style
{
    const char* name;          // also used as the macro's label
    const char* description;
    WarpMode recommendedWarp;  // spectral warp the style is designed around (set on the target oscillator's Warp 1 if it is off)
    float warpAmount;          // starting Warp 1 amount for that warp
};

int numStyles() noexcept;
const Style& style (int index) noexcept;

/** Calls `route (destination, amount)` for each modulation route of the style, for oscillator `osc` (0..2) and filter `filter` (0..1). */
void forEachRoute (int styleIndex, int osc, int filter, const std::function<void (PID, float)>& route);

} // namespace tessera::growl
