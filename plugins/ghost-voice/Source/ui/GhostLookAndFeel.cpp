#include "GhostLookAndFeel.h"

namespace gv::ui
{
GhostLookAndFeel::GhostLookAndFeel()
{
    using C = juce::Colour;
    setColour (juce::ResizableWindow::backgroundColourId, col::bg0);
    setColour (juce::Slider::rotarySliderFillColourId, col::cyan);
    setColour (juce::Slider::thumbColourId, col::text);
    setColour (juce::Slider::textBoxTextColourId, col::text);
    setColour (juce::Slider::textBoxOutlineColourId, C (0x00000000));
    setColour (juce::Label::textColourId, col::text);
    setColour (juce::ComboBox::backgroundColourId, C (0xff0a0f24));
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::outlineColourId, col::cardEdge);
    setColour (juce::ComboBox::arrowColourId, col::cyan);
    setColour (juce::PopupMenu::backgroundColourId, C (0xff0b1129));
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::cyan.withAlpha (0.22f));
    setColour (juce::PopupMenu::highlightedTextColourId, col::text);
    setColour (juce::PopupMenu::headerTextColourId, col::violet);
    setColour (juce::TooltipWindow::backgroundColourId, C (0xf0101838));
    setColour (juce::TooltipWindow::textColourId, col::text);
    setColour (juce::TooltipWindow::outlineColourId, col::cyan.withAlpha (0.5f));
    setColour (juce::AlertWindow::backgroundColourId, C (0xff0e1430));
    setColour (juce::AlertWindow::textColourId, col::text);
    setColour (juce::AlertWindow::outlineColourId, col::cyan.withAlpha (0.5f));
    setColour (juce::TextEditor::backgroundColourId, C (0xff060914));
    setColour (juce::TextEditor::textColourId, col::text);
    setColour (juce::TextEditor::outlineColourId, col::cardEdge);
    setColour (juce::TextEditor::focusedOutlineColourId, col::cyan);
    setColour (juce::TextButton::buttonColourId, C (0xff18204a));
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TextButton::textColourOnId, col::text);
}

void GhostLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float startAngle, float endAngle, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    const float size = juce::jmin (b.getWidth(), b.getHeight());
    auto c = b.getCentre();
    const float thick = juce::jmax (3.0f, size * 0.065f);
    const float rOuter = size * 0.5f - thick * 0.5f - 1.0f;
    const bool en = s.isEnabled();
    auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);

    // track
    juce::Path track;
    track.addCentredArc (c.x, c.y, rOuter, rOuter, 0.0f, startAngle, endAngle, true);
    g.setColour (col::faint.withAlpha (0.55f));
    g.strokePath (track, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc (from centre for bipolar parameters)
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float origin = bipolar ? startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle)
                                 : startAngle;
    const float angle = startAngle + pos * (endAngle - startAngle);
    if (std::abs (angle - origin) > 0.005f)
    {
        juce::Path v;
        v.addCentredArc (c.x, c.y, rOuter, rOuter, 0.0f, juce::jmin (origin, angle), juce::jmax (origin, angle), true);
        if (en)
        {
            g.setColour (accent.withAlpha (0.10f));
            g.strokePath (v, juce::PathStrokeType (thick * 2.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (accent.withAlpha (0.22f));
            g.strokePath (v, juce::PathStrokeType (thick * 1.6f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        g.setColour (accent);
        g.strokePath (v, juce::PathStrokeType (thick, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // body
    const float rBody = rOuter - thick * 1.4f;
    juce::ColourGradient body (juce::Colour (0xff2b3566), c.x - rBody * 0.5f, c.y - rBody * 0.8f,
                               juce::Colour (0xff0b1030), c.x + rBody * 0.6f, c.y + rBody, true);
    g.setGradientFill (body);
    g.fillEllipse (c.x - rBody, c.y - rBody, rBody * 2.0f, rBody * 2.0f);
    g.setColour (juce::Colours::white.withAlpha (0.10f));
    g.drawEllipse (c.x - rBody, c.y - rBody, rBody * 2.0f, rBody * 2.0f, 1.0f);

    // pointer
    juce::Path ptr;
    const float pl = rBody * 0.62f, pw = juce::jmax (2.0f, size * 0.035f);
    ptr.addRoundedRectangle (-pw * 0.5f, -rBody + 3.0f, pw, pl, pw * 0.5f);
    g.setColour (en ? accent.brighter (0.4f) : col::dim);
    g.fillPath (ptr, juce::AffineTransform::rotation (angle).translated (c.x, c.y));
}

void GhostLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float,
                                         float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const float cy = (float) y + (float) h * 0.5f;
    auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    juce::Rectangle<float> track ((float) x + 6.0f, cy - 4.0f, (float) w - 12.0f, 8.0f);
    g.setColour (juce::Colour (0xff070b1c));
    g.fillRoundedRectangle (track, 4.0f);
    g.setColour (col::cardEdge);
    g.drawRoundedRectangle (track, 4.0f, 1.0f);
    juce::ColourGradient grad (col::cyan, track.getX(), 0.0f, col::violet, track.getRight(), 0.0f, false);
    auto fill = track.withRight (pos).reduced (1.0f);
    if (s.isEnabled())
    {
        g.setColour (accent.withAlpha (0.18f));
        g.fillRoundedRectangle (fill.expanded (0.0f, 4.0f), 6.0f);
    }
    g.setGradientFill (grad);
    g.setOpacity (s.isEnabled() ? 1.0f : 0.4f);
    g.fillRoundedRectangle (fill, 3.0f);
    // thumb
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (pos - 11.0f, cy - 10.0f, 22.0f, 24.0f);
    juce::ColourGradient tg (juce::Colour (0xffeaf0ff), pos, cy - 10.0f, juce::Colour (0xff9aa7d8), pos, cy + 10.0f, false);
    g.setGradientFill (tg);
    g.fillEllipse (pos - 10.0f, cy - 10.0f, 20.0f, 20.0f);
}

void GhostLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState(), en = b.isEnabled();
    auto accent = b.findColour (juce::ToggleButton::tickColourId, false);
    if (accent == juce::Colour()) accent = col::cyan;
    if (b.getProperties().contains ("accent")) accent = juce::Colour ((juce::uint32) (int) b.getProperties()["accent"]);

    g.setColour (on ? accent.withAlpha (0.16f) : juce::Colour (0xff0a0f24));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (on ? accent.withAlpha (0.9f) : col::cardEdge.brighter (hi ? 0.4f : 0.0f));
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, down ? 2.0f : 1.2f);

    const float d = r.getHeight() * 0.38f;
    juce::Rectangle<float> led (r.getX() + r.getHeight() * 0.5f - d * 0.5f, r.getCentreY() - d * 0.5f, d, d);
    if (on && en)
    {
        g.setColour (accent.withAlpha (0.35f));
        g.fillEllipse (led.expanded (d * 0.5f));
    }
    g.setColour (on ? accent : col::faint);
    g.fillEllipse (led);
    g.setColour (on ? col::text : col::dim);
    g.setFont (font (12.5f, true));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (r.getHeight() * 0.95f).withTrimmedRight (6.0f),
                juce::Justification::centredLeft, true);
}

void GhostLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hi, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    auto accent = b.getProperties().contains ("accent") ? juce::Colour ((juce::uint32) (int) b.getProperties()["accent"]) : col::cyan;
    g.setColour (on ? accent.withAlpha (0.22f) : juce::Colour (0xff141b40).brighter (down ? 0.25f : hi ? 0.1f : 0.0f));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? accent : col::cardEdge.brighter (hi ? 0.3f : 0.0f));
    g.drawRoundedRectangle (r, 6.0f, on ? 1.5f : 1.0f);
}

void GhostLookAndFeel::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont (font (13.0f, true));
    g.setColour (b.isEnabled() ? (b.getToggleState() ? col::text : col::text.withAlpha (0.9f)) : col::dim);
    g.drawText (b.getButtonText(), b.getLocalBounds(), juce::Justification::centred, true);
}

void GhostLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool down, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (juce::Colour (0xff0a0f24));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (down ? col::cyan : col::cardEdge);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 16.0f, ay = (float) h * 0.5f;
    arrow.addTriangle (ax - 4.0f, ay - 2.0f, ax + 4.0f, ay - 2.0f, ax, ay + 3.0f);
    g.setColour (box.isEnabled() ? col::cyan : col::dim);
    g.fillPath (arrow);
}

void GhostLookAndFeel::positionComboBoxText (juce::ComboBox& box, juce::Label& l)
{
    l.setBounds (8, 1, box.getWidth() - 28, box.getHeight() - 2);
    l.setFont (getComboBoxFont (box));
}

void GhostLookAndFeel::drawPopupMenuBackground (juce::Graphics& g, int w, int h)
{
    g.fillAll (juce::Colour (0xff0b1129));
    g.setColour (col::cyan.withAlpha (0.45f));
    g.drawRect (0, 0, w, h, 1);
}

juce::Rectangle<int> GhostLookAndFeel::getTooltipBounds (const juce::String& tip, juce::Point<int> pos, juce::Rectangle<int> area)
{
    juce::AttributedString as;
    as.append (tip, font (13.0f), col::text);
    juce::TextLayout tl;
    tl.createLayout (as, 300.0f);
    const int w = (int) tl.getWidth() + 20, h = (int) tl.getHeight() + 14;
    return juce::Rectangle<int> (pos.x > area.getCentreX() ? pos.x - w - 12 : pos.x + 18,
                                 pos.y + 18, w, h).constrainedWithin (area);
}

void GhostLookAndFeel::drawTooltip (juce::Graphics& g, const juce::String& text, int w, int h)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (juce::Colour (0xf2101838));
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (col::cyan.withAlpha (0.5f));
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    juce::AttributedString as;
    as.append (text, font (13.0f), col::text);
    juce::TextLayout tl;
    tl.createLayout (as, 300.0f);
    tl.draw (g, r.reduced (10.0f, 7.0f));
}
} // namespace gv::ui
