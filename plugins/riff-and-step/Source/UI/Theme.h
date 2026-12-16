// Riff and Step - shared palette + font helper (header only).
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "../Engine/RiffEngine.h"

namespace rsui {
namespace pal {
inline const juce::Colour bg      { 0xff0d0b14 };
inline const juce::Colour panel   { 0xff171421 };
inline const juce::Colour panelHi { 0xff211c30 };
inline const juce::Colour line    { 0xff342d4a };
inline const juce::Colour amber   { 0xffffb347 };   // primary accent
inline const juce::Colour violet  { 0xff9b7bff };   // secondary accent
inline const juce::Colour mint    { 0xff4df0b5 };   // playhead / active
inline const juce::Colour red     { 0xffff5c7a };   // lock / warning
inline const juce::Colour text    { 0xffeae6f5 };
inline const juce::Colour dim     { 0xff8b84a3 };
}
// One accent colour per lane (index = rs::Lane).
inline juce::Colour laneColour(int lane)
{
    static const juce::uint32 c[rs::NumLanes] = { 0xffffb347, 0xff9b7bff, 0xff5cc8ff, 0xffff6f91, 0xff4df0b5,
                                                  0xfff2e55c, 0xffff9a5c, 0xffc58bff, 0xff6fe0ff, 0xff8be07a };
    return juce::Colour(c[juce::jlimit(0, rs::NumLanes - 1, lane)]);
}
inline juce::Font uiFont(float h, bool bold = false)
{
    return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain));
}
}
