#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>

namespace gv::ui
{
namespace col
{
    inline const juce::Colour bg0     { 0xff060914 };
    inline const juce::Colour bg1     { 0xff0e1430 };
    inline const juce::Colour card    { 0xff0f1632 };
    inline const juce::Colour cardEdge{ 0xff252f5a };
    inline const juce::Colour cyan    { 0xff5ee6ff };
    inline const juce::Colour violet  { 0xffa683ff };
    inline const juce::Colour pink    { 0xffff7ab8 };
    inline const juce::Colour text    { 0xffe3e9ff };
    inline const juce::Colour dim     { 0xff8793bd };
    inline const juce::Colour faint   { 0xff3a4573 };
}

inline juce::Font font (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

// Help-text routing: any component tagged with a parameter ID shows its help in the footer.
inline void setHelpId (juce::Component& c, const juce::String& id) { c.getProperties().set ("helpId", id); }
inline juce::String findHelpId (juce::Component* c)
{
    for (; c != nullptr; c = c->getParentComponent())
        if (c->getProperties().contains ("helpId"))
            return c->getProperties()["helpId"].toString();
    return {};
}

// Ghost silhouette inside the unit square.
inline juce::Path ghostPath()
{
    juce::Path p;
    p.startNewSubPath (0.1f, 0.85f);
    p.lineTo (0.1f, 0.5f);
    p.cubicTo (0.1f, -0.02f, 0.9f, -0.02f, 0.9f, 0.5f);
    p.lineTo (0.9f, 0.85f);
    for (int i = 0; i < 4; ++i)
    {
        const float x0 = 0.9f - 0.2f * (float) i;
        p.quadraticTo (x0 - 0.1f, 1.04f, x0 - 0.2f, 0.85f);
    }
    p.closeSubPath();
    p.setUsingNonZeroWinding (false);
    p.addEllipse (0.29f, 0.36f, 0.12f, 0.17f);
    p.addEllipse (0.59f, 0.36f, 0.12f, 0.17f);
    return p;
}
} // namespace gv::ui
