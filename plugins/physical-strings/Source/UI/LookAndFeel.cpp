#include "LookAndFeel.h"

namespace ps::ui
{
StringsLookAndFeel::StringsLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, Colours::bg);
    setColour(juce::Slider::textBoxTextColourId, Colours::text);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Label::textColourId, Colours::text);
    setColour(juce::ComboBox::backgroundColourId, Colours::panel);
    setColour(juce::ComboBox::textColourId, Colours::text);
    setColour(juce::ComboBox::outlineColourId, Colours::panelEdge);
    setColour(juce::ComboBox::arrowColourId, Colours::accent);
    setColour(juce::PopupMenu::backgroundColourId, Colours::panel);
    setColour(juce::PopupMenu::textColourId, Colours::text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, Colours::accentDim);
    setColour(juce::PopupMenu::highlightedTextColourId, Colours::ivory);
    setColour(juce::TextButton::textColourOffId, Colours::text);
    setColour(juce::TextButton::textColourOnId, Colours::bg);
    setColour(juce::TooltipWindow::backgroundColourId, Colours::panel);
    setColour(juce::TooltipWindow::textColourId, Colours::text);
    setColour(juce::TooltipWindow::outlineColourId, Colours::accentDim);
}

void StringsLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(3.0f);
    const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto c = bounds.getCentre();
    const float angle = start + pos * (end - start);
    const bool enabled = s.isEnabled();
    const float alpha = enabled ? 1.0f : 0.35f;

    juce::Path track;
    track.addCentredArc(c.x, c.y, radius - 2, radius - 2, 0, start, end, true);
    g.setColour(Colours::panelEdge.withAlpha(alpha));
    g.strokePath(track, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = bipolar ? start + (float) ((0 - s.getMinimum()) / (s.getMaximum() - s.getMinimum())) * (end - start) : start;
    juce::Path arc;
    arc.addCentredArc(c.x, c.y, radius - 2, radius - 2, 0, juce::jmin(from, angle), juce::jmax(from, angle), true);
    g.setColour(Colours::accent.withAlpha(alpha));
    g.strokePath(arc, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    const float capR = radius * 0.68f;
    juce::ColourGradient grad(Colours::steel.withAlpha(alpha), c.x - capR * 0.4f, c.y - capR * 0.6f,
                              juce::Colour(0xff9aa3b2).withAlpha(alpha), c.x + capR * 0.5f, c.y + capR, true);
    g.setGradientFill(grad);
    g.fillEllipse(c.x - capR, c.y - capR, capR * 2, capR * 2);
    g.setColour(juce::Colours::black.withAlpha(0.35f * alpha));
    g.drawEllipse(c.x - capR, c.y - capR, capR * 2, capR * 2, 1.0f);

    juce::Path tick;
    tick.addRoundedRectangle(-1.5f, -capR + 3, 3.0f, capR * 0.5f, 1.5f);
    g.setColour(Colours::bg.withAlpha(alpha));
    g.fillPath(tick, juce::AffineTransform::rotation(angle).translated(c.x, c.y));
}

void StringsLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    const bool on = b.getToggleState();
    g.setColour(on ? Colours::accent : (down ? Colours::panelEdge.brighter(0.2f) : over ? Colours::panelEdge.brighter(0.1f) : Colours::panel));
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(on ? Colours::accent.brighter(0.3f) : Colours::panelEdge);
    g.drawRoundedRectangle(r, 5.0f, 1.0f);
}

void StringsLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont(getTextButtonFont(b, b.getHeight()));
    g.setColour(b.getToggleState() ? Colours::bg : (b.isEnabled() ? Colours::text : Colours::textDim.withAlpha(0.5f)));
    g.drawFittedText(b.getButtonText(), b.getLocalBounds().reduced(4, 2), juce::Justification::centred, 2);
}

void StringsLookAndFeel::drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    auto r = juce::Rectangle<float>(0, 0, (float) w, (float) h).reduced(0.5f);
    g.setColour(Colours::panel);
    g.fillRoundedRectangle(r, 5.0f);
    g.setColour(Colours::panelEdge);
    g.drawRoundedRectangle(r, 5.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 14, ay = (float) h * 0.5f;
    arrow.addTriangle(ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour(Colours::accent);
    g.fillPath(arrow);
}

juce::Label* StringsLookAndFeel::createSliderTextBox(juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox(s);
    l->setFont(juce::Font(juce::FontOptions(11.5f)));
    l->setColour(juce::Label::textColourId, Colours::textDim);
    l->setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    l->setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    return l;
}
} // namespace ps::ui
