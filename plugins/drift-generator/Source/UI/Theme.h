// Drift Generator - shared palette + font helper (header only).
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Engine/DriftEngine.h"

namespace dgui {
namespace pal {
inline const juce::Colour bg      { 0xff0a1016 };
inline const juce::Colour panel   { 0xff111b24 };
inline const juce::Colour panelHi { 0xff192a37 };
inline const juce::Colour line    { 0xff2a3f50 };
inline const juce::Colour amber   { 0xff7fe3d4 };   // primary accent (teal)
inline const juce::Colour violet  { 0xffb59cff };   // secondary accent
inline const juce::Colour mint    { 0xffffd27a };   // playhead / active (warm gold)
inline const juce::Colour red     { 0xffff6b81 };
inline const juce::Colour text    { 0xffe6f0f5 };
inline const juce::Colour dim     { 0xff7f93a3 };
}
// One accent colour per loop.
inline juce::Colour loopColour(int loop)
{
    static const juce::uint32 c[dg::kNumLoops] = { 0xff7fe3d4, 0xffb59cff, 0xffffa86b, 0xff7ab8ff };
    return juce::Colour(c[juce::jlimit(0, dg::kNumLoops - 1, loop)]);
}
inline juce::Font uiFont(float h, bool bold = false)
{
    return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain));
}
}
