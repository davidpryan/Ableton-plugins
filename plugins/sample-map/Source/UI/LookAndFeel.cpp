#include "LookAndFeel.h"

namespace sm::ui
{
juce::Colour colours::category(Category c)
{
    switch (c)
    {
        case Category::Kick: return juce::Colour(0xffff6b5a);
        case Category::Snare: return juce::Colour(0xffffb347);
        case Category::Clap: return juce::Colour(0xfff7e06b);
        case Category::ClosedHat: return juce::Colour(0xff7ee081);
        case Category::OpenHat: return juce::Colour(0xff4fd1c5);
        case Category::Cymbal: return juce::Colour(0xff5aa9ff);
        case Category::Tom: return juce::Colour(0xffb08cff);
        case Category::Perc: return juce::Colour(0xffff7fd1);
        case Category::Bass808: return juce::Colour(0xffe2483d);
        default: return juce::Colour(0xff9aa3ad);
    }
}

juce::Colour colours::pad(int p)
{
    static const juce::uint32 c[8] = { 0xffff6b5a, 0xffffb347, 0xfff7e06b, 0xff7ee081, 0xff4fd1c5, 0xff5aa9ff, 0xffb08cff, 0xffff7fd1 };
    return juce::Colour(c[p & 7]);
}

SampleMapLookAndFeel::SampleMapLookAndFeel()
{
    using namespace colours;
    setColour(juce::ResizableWindow::backgroundColourId, bg);
    setColour(juce::Slider::textBoxTextColourId, text);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::Label::textColourId, text);
    setColour(juce::ComboBox::backgroundColourId, panelHi);
    setColour(juce::ComboBox::textColourId, text);
    setColour(juce::ComboBox::outlineColourId, outline);
    setColour(juce::ComboBox::arrowColourId, dim);
    setColour(juce::PopupMenu::backgroundColourId, panel);
    setColour(juce::PopupMenu::textColourId, text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha(0.25f));
    setColour(juce::PopupMenu::highlightedTextColourId, text);
    setColour(juce::TextEditor::backgroundColourId, panelHi);
    setColour(juce::TextEditor::textColourId, text);
    setColour(juce::TextEditor::outlineColourId, outline);
    setColour(juce::TextEditor::focusedOutlineColourId, accent);
    setColour(juce::TextButton::textColourOffId, text);
    setColour(juce::TextButton::textColourOnId, bg);
    setColour(juce::ToggleButton::textColourId, text);
    setColour(juce::TooltipWindow::backgroundColourId, panelHi);
    setColour(juce::TooltipWindow::textColourId, text);
    setColour(juce::TooltipWindow::outlineColourId, outline);
}

void SampleMapLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto b = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).reduced(3.0f);
    const float r = juce::jmin(b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float a = start + pos * (end - start);
    const juce::Colour col = s.findColour(juce::Slider::rotarySliderFillColourId, true).isTransparent() ? colours::accent : s.findColour(juce::Slider::rotarySliderFillColourId);
    juce::Path track;
    track.addCentredArc(c.x, c.y, r - 2, r - 2, 0, start, end, true);
    g.setColour(colours::outline);
    g.strokePath(track, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // Bipolar knobs fill from the centre.
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = bipolar ? (start + end) * 0.5f : start;
    juce::Path fill;
    fill.addCentredArc(c.x, c.y, r - 2, r - 2, 0, juce::jmin(from, a), juce::jmax(from, a), true);
    g.setColour(col);
    g.strokePath(fill, juce::PathStrokeType(3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour(colours::panelHi);
    g.fillEllipse(c.x - r + 6, c.y - r + 6, (r - 6) * 2, (r - 6) * 2);
    g.setColour(colours::text);
    g.drawLine(c.x + std::sin(a) * (r * 0.25f), c.y - std::cos(a) * (r * 0.25f), c.x + std::sin(a) * (r - 7), c.y - std::cos(a) * (r - 7), 2.0f);
}

void SampleMapLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&)
{
    const float cy = y + h * 0.5f;
    g.setColour(colours::outline);
    g.fillRoundedRectangle((float) x, cy - 2, (float) w, 4, 2);
    g.setColour(colours::accent);
    g.fillRoundedRectangle((float) x, cy - 2, pos - x, 4, 2);
    g.setColour(colours::text);
    g.fillEllipse(pos - 6, cy - 6, 12, 12);
}

void SampleMapLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    const bool on = b.getToggleState();
    juce::Colour base = b.findColour(juce::TextButton::buttonColourId);
    if (base == juce::Colour()) base = colours::panelHi;
    juce::Colour fill = on ? b.findColour(juce::TextButton::buttonOnColourId) : base;
    if (on && fill == juce::Colour()) fill = colours::accent;
    if (over) fill = fill.brighter(0.08f);
    if (down) fill = fill.brighter(0.18f);
    g.setColour(fill);
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(on ? fill.brighter(0.2f) : colours::outline);
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
}

void SampleMapLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont(getTextButtonFont(b, b.getHeight()));
    g.setColour(b.getToggleState() ? colours::bg : (b.isEnabled() ? colours::text : colours::dim));
    g.drawFittedText(b.getButtonText(), b.getLocalBounds().reduced(3, 1), juce::Justification::centred, 1);
}

void SampleMapLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat();
    auto box = r.removeFromLeft(r.getHeight()).reduced(4.0f);
    g.setColour(b.getToggleState() ? colours::accent : colours::panelHi.brighter(over ? 0.1f : 0.0f));
    g.fillRoundedRectangle(box, 3.0f);
    g.setColour(colours::outline);
    g.drawRoundedRectangle(box, 3.0f, 1.0f);
    g.setColour(colours::text);
    g.setFont(juce::FontOptions(12.0f));
    g.drawFittedText(b.getButtonText(), r.toNearestInt().withTrimmedLeft(2), juce::Justification::centredLeft, 1);
}

void SampleMapLookAndFeel::drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox&)
{
    auto r = juce::Rectangle<float>(0, 0, (float) w, (float) h).reduced(0.5f);
    g.setColour(colours::panelHi);
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(colours::outline);
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
    juce::Path arrow;
    const float ax = w - 14.0f, ay = h * 0.5f;
    arrow.addTriangle(ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour(colours::dim);
    g.fillPath(arrow);
}

juce::Label* SampleMapLookAndFeel::createSliderTextBox(juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox(s);
    l->setFont(juce::FontOptions(11.0f));
    l->setColour(juce::Label::textColourId, colours::dim);
    l->setColour(juce::Label::outlineColourId, juce::Colours::transparentBlack);
    l->setColour(juce::Label::backgroundColourId, juce::Colours::transparentBlack);
    return l;
}
} // namespace sm::ui
