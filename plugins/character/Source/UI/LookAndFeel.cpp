#include "LookAndFeel.h"

namespace ch::ui
{
CharacterLookAndFeel::CharacterLookAndFeel()
{
    setColour(juce::ResizableWindow::backgroundColourId, colours::bg);
    setColour(juce::ComboBox::backgroundColourId, colours::panelHi);
    setColour(juce::ComboBox::textColourId, colours::text);
    setColour(juce::ComboBox::outlineColourId, colours::outline);
    setColour(juce::ComboBox::arrowColourId, colours::dim);
    setColour(juce::PopupMenu::backgroundColourId, colours::panel);
    setColour(juce::PopupMenu::textColourId, colours::text);
    setColour(juce::PopupMenu::highlightedBackgroundColourId, colours::accent.withAlpha(0.35f));
    setColour(juce::PopupMenu::headerTextColourId, colours::dim);
    setColour(juce::Label::textColourId, colours::text);
    setColour(juce::Slider::textBoxTextColourId, colours::text);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour(juce::TextButton::buttonColourId, colours::panelHi);
    setColour(juce::TextButton::buttonOnColourId, colours::accent);
    setColour(juce::TextButton::textColourOffId, colours::text);
    setColour(juce::TextButton::textColourOnId, juce::Colours::black);
    setColour(juce::TextEditor::backgroundColourId, colours::panelHi);
    setColour(juce::TextEditor::textColourId, colours::text);
    setColour(juce::TextEditor::highlightColourId, colours::accent.withAlpha(0.4f));
    setColour(juce::CaretComponent::caretColourId, colours::accent);
}

void CharacterLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto accent = s.findColour(juce::Slider::rotarySliderFillColourId);
    const float size = (float) std::min(w, h) - 6.0f;
    const auto c = juce::Rectangle<float>((float) x, (float) y, (float) w, (float) h).getCentre();
    const float r = size * 0.5f;
    const float stroke = juce::jmax(2.5f, r * 0.13f);
    const float angle = start + pos * (end - start);

    // body
    g.setColour(colours::panelHi);
    g.fillEllipse(c.x - r * 0.72f, c.y - r * 0.72f, r * 1.44f, r * 1.44f);
    g.setColour(colours::outline);
    g.drawEllipse(c.x - r * 0.72f, c.y - r * 0.72f, r * 1.44f, r * 1.44f, 1.0f);

    juce::Path track;
    track.addCentredArc(c.x, c.y, r - stroke * 0.5f, r - stroke * 0.5f, 0, start, end, true);
    g.setColour(colours::outline);
    g.strokePath(track, juce::PathStrokeType(stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // bipolar knobs fill from the centre
    const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
    const float from = bipolar ? (start + end) * 0.5f : start;
    juce::Path val;
    val.addCentredArc(c.x, c.y, r - stroke * 0.5f, r - stroke * 0.5f, 0, std::min(from, angle), std::max(from, angle), true);
    g.setColour(s.isEnabled() ? accent : colours::dim);
    g.strokePath(val, juce::PathStrokeType(stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    juce::Path ptr;
    ptr.addRoundedRectangle(-1.5f, -r * 0.68f, 3.0f, r * 0.38f, 1.5f);
    g.setColour(colours::text);
    g.fillPath(ptr, juce::AffineTransform::rotation(angle).translated(c.x, c.y));
}

void CharacterLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced(0.5f);
    const bool on = b.getToggleState();
    auto base = on ? b.findColour(juce::TextButton::buttonOnColourId) : b.findColour(juce::TextButton::buttonColourId);
    if (over) base = base.brighter(0.08f);
    if (down) base = base.darker(0.1f);
    g.setColour(base);
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(on ? base.brighter(0.2f) : colours::outline);
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
}

void CharacterLookAndFeel::drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    g.setFont(getTextButtonFont(b, b.getHeight()));
    g.setColour(b.getToggleState() ? b.findColour(juce::TextButton::textColourOnId) : b.findColour(juce::TextButton::textColourOffId));
    if (!b.isEnabled()) g.setColour(colours::dim);
    g.drawFittedText(b.getButtonText(), b.getLocalBounds().reduced(3, 0), juce::Justification::centred, 1);
}

void CharacterLookAndFeel::drawComboBox(juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box)
{
    auto r = juce::Rectangle<float>(0, 0, (float) w, (float) h).reduced(0.5f);
    g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
    g.fillRoundedRectangle(r, 4.0f);
    g.setColour(box.findColour(juce::ComboBox::outlineColourId));
    g.drawRoundedRectangle(r, 4.0f, 1.0f);
    juce::Path arrow;
    const float ax = (float) w - 14.0f, ay = (float) h * 0.5f;
    arrow.addTriangle(ax - 4, ay - 2, ax + 4, ay - 2, ax, ay + 3);
    g.setColour(box.findColour(juce::ComboBox::arrowColourId));
    g.fillPath(arrow);
}

juce::Label* CharacterLookAndFeel::createSliderTextBox(juce::Slider& s)
{
    auto* l = LookAndFeel_V4::createSliderTextBox(s);
    l->setFont(juce::Font(juce::FontOptions(11.5f)));
    l->setJustificationType(juce::Justification::centred);
    l->setColour(juce::Label::textColourId, colours::dim);
    l->setColour(juce::Label::outlineWhenEditingColourId, colours::accent);
    return l;
}

void CharacterLookAndFeel::drawLabel(juce::Graphics& g, juce::Label& l)
{
    if (l.isBeingEdited()) return;
    g.setColour(l.findColour(juce::Label::textColourId).withMultipliedAlpha(l.isEnabled() ? 1.0f : 0.5f));
    g.setFont(l.getFont());
    g.drawFittedText(l.getText(), l.getLocalBounds(), l.getJustificationType(), 1, 0.9f);
}
} // namespace ch::ui
