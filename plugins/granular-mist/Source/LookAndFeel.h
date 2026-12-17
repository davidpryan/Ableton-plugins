#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>

// Granular Mist look and feel. All colours live in mist::ui::col.
namespace mist::ui
{
namespace col
{
    inline const juce::Colour bg0       { 0xff090d10 };
    inline const juce::Colour bg1       { 0xff10161b };
    inline const juce::Colour panel     { 0xff151d23 };
    inline const juce::Colour panelEdge { 0xff2a3a44 };
    inline const juce::Colour knobBody  { 0xff24323b };
    inline const juce::Colour track     { 0xff22313b };
    inline const juce::Colour text      { 0xffe6eff2 };
    inline const juce::Colour textDim   { 0xff84979f };
    inline const juce::Colour ice       { 0xff8ff0e0 };
    inline const juce::Colour warn      { 0xffffb347 };
    inline const juce::Colour hot       { 0xffff5a6e };
    inline const juce::Colour good      { 0xff58e0a0 };
    inline const juce::Colour morph     { 0xffffa34d };

    inline juce::Colour modeColour (int i)
    {
        static const std::array<juce::Colour, 3> c {
            juce::Colour (0xff7fd6ff),   // Cloud
            juce::Colour (0xffc59bff),   // Echo
            juce::Colour (0xffffb86b)    // Spectral
        };
        return c[(size_t) juce::jlimit (0, 2, i)];
    }
}

class MistLookAndFeel : public juce::LookAndFeel_V4
{
public:
    float scale = 1.0f;                      // editor size / 960
    juce::Colour accent = col::modeColour (0);

    MistLookAndFeel()
    {
        setColour (juce::ResizableWindow::backgroundColourId, col::bg0);
        setColour (juce::Slider::textBoxTextColourId, col::text);
        setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
        setColour (juce::Slider::textBoxHighlightColourId, col::panelEdge);
        setColour (juce::Label::textColourId, col::text);
        setColour (juce::TextEditor::backgroundColourId, col::bg0);
        setColour (juce::TextEditor::textColourId, col::text);
        setColour (juce::TextEditor::outlineColourId, col::panelEdge);
        setColour (juce::ComboBox::textColourId, col::text);
        setColour (juce::PopupMenu::backgroundColourId, col::bg1);
        setColour (juce::PopupMenu::textColourId, col::text);
        setColour (juce::PopupMenu::headerTextColourId, col::textDim);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::panelEdge);
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::TooltipWindow::backgroundColourId, col::bg1);
        setColour (juce::TooltipWindow::textColourId, col::text);
        setColour (juce::TooltipWindow::outlineColourId, col::panelEdge);
        setColour (juce::AlertWindow::backgroundColourId, col::bg1);
        setColour (juce::AlertWindow::textColourId, col::text);
        setColour (juce::AlertWindow::outlineColourId, col::panelEdge);
        setColour (juce::TextButton::buttonColourId, col::panel);
        setColour (juce::TextButton::textColourOffId, col::text);
        setColour (juce::TextButton::textColourOnId, col::bg0);
    }

    juce::Font font (float h, bool bold = false) const
    {
        return juce::Font (juce::FontOptions (juce::jmax (6.0f, h * scale),
                                              bold ? juce::Font::bold : juce::Font::plain));
    }

    //==========================================================================
    juce::Font getLabelFont (juce::Label& l) override
    {
        if (dynamic_cast<juce::Slider*> (l.getParentComponent()) != nullptr)
            return font (11.5f);
        return l.getFont();
    }
    juce::Font getPopupMenuFont() override       { return font (14.0f); }
    juce::Font getComboBoxFont (juce::ComboBox& b) override
    {
        return juce::Font (juce::FontOptions ((float) b.getHeight() * 0.5f));
    }
    juce::Font getTextButtonFont (juce::TextButton&, int h) override
    {
        return juce::Font (juce::FontOptions ((float) h * 0.45f, juce::Font::bold));
    }
    juce::Font getAlertWindowMessageFont() override { return font (14.0f); }
    juce::Font getAlertWindowTitleFont() override   { return font (18.0f, true); }

    //==========================================================================
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.0f);
        const float d = juce::jmin (area.getWidth(), area.getHeight());
        auto b = area.withSizeKeepingCentre (d, d);
        const auto c = b.getCentre();
        const float radius = d * 0.5f;
        const float thick = juce::jmax (2.0f, d * 0.085f);
        const float arcR = radius - thick * 0.5f - 0.5f;
        const bool en = s.isEnabled();
        const float alpha = en ? 1.0f : 0.4f;
        const bool hot = s.isMouseOverOrDragging() && en;

        juce::Path trk;
        trk.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (col::track.withAlpha (alpha));
        g.strokePath (trk, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        const float angle = startAngle + pos * (endAngle - startAngle);
        float a0 = startAngle;
        if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
            a0 = startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle);
        const float lo = juce::jmin (a0, angle), hi = juce::jmax (a0, angle);
        if (hi - lo > 0.003f)
        {
            juce::Path val;
            val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, lo, hi, true);
            if (hot)
            {
                g.setColour (accent.withAlpha (0.25f));
                g.strokePath (val, juce::PathStrokeType (thick * 1.9f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            }
            g.setColour ((hot ? accent.brighter (0.25f) : accent).withAlpha (alpha));
            g.strokePath (val, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // morph modulation: thin arc inside the value arc from the knob position to the morphed position
        const float modN = (float) (double) s.getProperties().getWithDefault ("mod", -1.0);
        if (modN >= 0.0f && en)
        {
            const float ma = startAngle + modN * (endAngle - startAngle);
            const float mr = arcR - thick * 0.95f;
            juce::Path mp;
            mp.addCentredArc (c.x, c.y, mr, mr, 0.0f, juce::jmin (angle, ma), juce::jmax (angle, ma), true);
            g.setColour (col::morph.withAlpha (0.9f));
            g.strokePath (mp, juce::PathStrokeType (juce::jmax (1.5f, thick * 0.35f), juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            const float dr = juce::jmax (2.0f, thick * 0.5f);
            g.fillEllipse (c.x + std::sin (ma) * mr - dr, c.y - std::cos (ma) * mr - dr, dr * 2.0f, dr * 2.0f);
        }

        const float br = radius * 0.66f;
        juce::ColourGradient grad (col::knobBody.brighter (0.35f), c.x - br * 0.5f, c.y - br * 0.7f,
                                   col::knobBody.darker (0.6f), c.x + br * 0.5f, c.y + br * 0.8f, false);
        g.setGradientFill (grad);
        g.fillEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f);
        g.setColour (col::panelEdge.withAlpha (alpha));
        g.drawEllipse (c.x - br, c.y - br, br * 2.0f, br * 2.0f, 1.0f);

        const float sa = std::sin (angle), ca = std::cos (angle);
        g.setColour ((hot ? juce::Colours::white : col::text).withAlpha (alpha));
        g.drawLine (c.x + sa * br * 0.35f, c.y - ca * br * 0.35f,
                    c.x + sa * br * 0.88f, c.y - ca * br * 0.88f,
                    juce::jmax (1.5f, d * 0.045f));
    }

    //==========================================================================
    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (0.5f);
        const float cr = r.getHeight() * 0.22f;
        const bool on = b.getToggleState();
        const bool isMode = b.getProperties().contains ("mode");
        juce::Colour base = col::panel;
        if (isMode)
        {
            auto mc = col::modeColour ((int) b.getProperties()["mode"]);
            if (on)
            {
                juce::ColourGradient grad (mc.brighter (0.2f), r.getX(), r.getY(), mc.darker (0.35f), r.getX(), r.getBottom(), false);
                g.setGradientFill (grad);
                g.fillRoundedRectangle (r, cr);
                return;
            }
            g.setColour (base.brighter (down ? 0.25f : over ? 0.12f : 0.0f));
            g.fillRoundedRectangle (r, cr);
            g.setColour (mc.withAlpha (over ? 0.8f : 0.35f));
            g.drawRoundedRectangle (r, cr, 1.2f);
            return;
        }
        if (on)
            base = accent.darker (0.45f);
        if (! b.isEnabled())
            base = base.withAlpha (0.5f);
        g.setColour (base.brighter (down ? 0.25f : over ? 0.12f : 0.0f));
        g.fillRoundedRectangle (r, cr);
        g.setColour (on ? accent : col::panelEdge);
        g.drawRoundedRectangle (r, cr, 1.0f);
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        const bool isMode = b.getProperties().contains ("mode");
        juce::Colour tc = col::text;
        if (isMode && b.getToggleState()) tc = col::bg0;
        if (! b.isEnabled()) tc = tc.withAlpha (0.4f);
        g.setColour (tc);
        g.setFont (juce::Font (juce::FontOptions ((float) b.getHeight() * (isMode ? 0.4f : 0.42f), juce::Font::bold)));
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (2), juce::Justification::centred, 1);
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.0f);
        const bool on = b.getToggleState();
        const float alpha = b.isEnabled() ? 1.0f : 0.4f;

        if (b.getProperties()["style"].toString() == "freeze")
        {
            const auto ice = col::ice;
            juce::ColourGradient grad (on ? ice.withAlpha (0.85f) : col::knobBody, r.getX(), r.getY(),
                                       on ? ice.darker (0.55f) : col::panel, r.getX(), r.getBottom(), false);
            g.setGradientFill (grad);
            g.fillRoundedRectangle (r, r.getHeight() * 0.2f);
            g.setColour (on ? ice.brighter (0.4f) : (over ? ice.withAlpha (0.6f) : col::panelEdge));
            g.drawRoundedRectangle (r, r.getHeight() * 0.2f, 1.5f);

            const auto c = juce::Point<float> (r.getX() + r.getHeight() * 0.52f, r.getCentreY());
            const float rad = r.getHeight() * 0.22f;
            g.setColour (on ? col::bg0 : ice);
            for (int k = 0; k < 3; ++k)
            {
                const float a = (float) k * juce::MathConstants<float>::pi / 3.0f;
                g.drawLine (c.x - std::sin (a) * rad, c.y - std::cos (a) * rad,
                            c.x + std::sin (a) * rad, c.y + std::cos (a) * rad, juce::jmax (1.5f, rad * 0.18f));
            }
            g.setColour (on ? col::bg0 : col::text);
            g.setFont (juce::Font (juce::FontOptions (r.getHeight() * 0.26f, juce::Font::bold)));
            g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (r.getHeight() * 0.95f).toNearestInt(), juce::Justification::centredLeft, 1, 0.7f);
            return;
        }

        const float h = r.getHeight();
        const float pw = juce::jmin (h * 1.7f, r.getWidth() * 0.45f), ph = juce::jmin (h * 0.62f, pw * 0.55f);
        auto pill = juce::Rectangle<float> (r.getX() + 2.0f, r.getCentreY() - ph * 0.5f, pw, ph);
        g.setColour ((on ? accent.darker (0.3f) : col::track).withAlpha (alpha));
        g.fillRoundedRectangle (pill, ph * 0.5f);
        g.setColour ((over ? col::text : col::panelEdge).withAlpha (alpha));
        g.drawRoundedRectangle (pill, ph * 0.5f, 1.0f);
        const float kr = ph * 0.36f;
        const float kx = on ? pill.getRight() - ph * 0.5f : pill.getX() + ph * 0.5f;
        g.setColour ((on ? juce::Colours::white : col::textDim).withAlpha (alpha));
        g.fillEllipse (kx - kr, pill.getCentreY() - kr, kr * 2.0f, kr * 2.0f);

        g.setColour (col::text.withAlpha (alpha));
        g.setFont (juce::Font (juce::FontOptions (juce::jmin (h * 0.55f, 15.0f * scale))));
        g.drawFittedText (b.getButtonText(), r.withTrimmedLeft (pw + 6.0f).toNearestInt(), juce::Justification::centredLeft, 1, 0.6f);
    }

    //==========================================================================
    void drawComboBox (juce::Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
        const float cr = (float) h * 0.22f;
        g.setColour (col::knobBody.brighter (down ? 0.2f : box.isMouseOver() ? 0.1f : 0.0f).withAlpha (box.isEnabled() ? 1.0f : 0.5f));
        g.fillRoundedRectangle (r, cr);
        g.setColour (box.isMouseOver() ? accent : col::panelEdge);
        g.drawRoundedRectangle (r, cr, 1.0f);
        const float ax = (float) w - (float) h * 0.55f, ay = (float) h * 0.5f, as = (float) h * 0.14f;
        juce::Path p;
        p.addTriangle (ax - as, ay - as * 0.6f, ax + as, ay - as * 0.6f, ax, ay + as * 0.8f);
        g.setColour (accent);
        g.fillPath (p);
    }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& l) override
    {
        l.setBounds (6, 1, box.getWidth() - box.getHeight(), box.getHeight() - 2);
        l.setFont (getComboBoxFont (box));
        l.setMinimumHorizontalScale (0.6f);
    }

    void drawPopupMenuBackground (juce::Graphics& g, int w, int h) override
    {
        g.fillAll (col::bg1);
        g.setColour (col::panelEdge);
        g.drawRect (0, 0, w, h, 1);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& textToDraw, int w, int h) override
    {
        g.fillAll (col::bg1);
        g.setColour (col::panelEdge);
        g.drawRect (0, 0, w, h, 1);
        juce::AttributedString as;
        as.setJustification (juce::Justification::centredLeft);
        as.append (textToDraw, font (12.5f), col::text);
        juce::TextLayout tl;
        tl.createLayout (as, (float) w - 12.0f);
        tl.draw (g, juce::Rectangle<float> (6.0f, 3.0f, (float) w - 12.0f, (float) h - 6.0f));
    }
    juce::Rectangle<int> getTooltipBounds (const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> parent) override
    {
        juce::AttributedString as;
        as.append (tip, font (12.5f), col::text);
        juce::TextLayout tl;
        tl.createLayout (as, 300.0f * juce::jmax (1.0f, scale));
        const int w = (int) std::ceil (tl.getWidth()) + 14, h = (int) std::ceil (tl.getHeight()) + 8;
        return juce::Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - (w + 12) : pos.x + 24,
                                     pos.y > parent.getCentreY() ? pos.y - (h + 6) : pos.y + 6, w, h)
                   .constrainedWithin (parent);
    }

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MistLookAndFeel)
};

} // namespace mist::ui
