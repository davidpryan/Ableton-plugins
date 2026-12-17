#include "UIKit.h"

namespace dgui {

using namespace juce;

RangedAudioParameter* findParam (AudioProcessorValueTreeState& a, const String& id)
{
    auto* p = a.getParameter (id);
    jassert (p != nullptr);
    return p;
}

//==============================================================================
DgLookAndFeel::DgLookAndFeel()
{
    setColour (ResizableWindow::backgroundColourId, pal::bg);
    setColour (Slider::rotarySliderFillColourId, pal::amber);
    setColour (ComboBox::backgroundColourId, pal::panelHi);
    setColour (ComboBox::textColourId, pal::text);
    setColour (ComboBox::outlineColourId, pal::line);
    setColour (ComboBox::arrowColourId, pal::amber);
    setColour (PopupMenu::backgroundColourId, pal::panel);
    setColour (PopupMenu::textColourId, pal::text);
    setColour (PopupMenu::highlightedBackgroundColourId, pal::amber.withAlpha (0.25f));
    setColour (PopupMenu::highlightedTextColourId, pal::text);
    setColour (TextButton::buttonColourId, pal::panelHi);
    setColour (TextButton::textColourOffId, pal::text);
    setColour (TextButton::textColourOnId, pal::bg);
    setColour (TextEditor::backgroundColourId, pal::panelHi);
    setColour (TextEditor::textColourId, pal::text);
    setColour (TextEditor::outlineColourId, pal::line);
    setColour (AlertWindow::backgroundColourId, pal::panel);
    setColour (AlertWindow::textColourId, pal::text);
    setColour (AlertWindow::outlineColourId, pal::line);
    setColour (TooltipWindow::backgroundColourId, pal::panelHi);
    setColour (TooltipWindow::textColourId, pal::text);
    setColour (TooltipWindow::outlineColourId, pal::amber);
}

void DgLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos,
                                      float startA, float endA, Slider& s)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (2.f);
    const float d = jmin (b.getWidth(), b.getHeight());
    auto c = b.getCentre();
    const float r = d * 0.5f;
    const auto accent = s.findColour (Slider::rotarySliderFillColourId);
    const bool on = s.isEnabled();
    const float arcR = r - 2.5f;
    const float angle = startA + pos * (endA - startA);

    Path track;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0.f, startA, endA, true);
    g.setColour (pal::line);
    g.strokePath (track, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));

    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    float a0 = startA;
    if (bipolar)
        a0 = startA + (float) s.valueToProportionOfLength (0.0) * (endA - startA);
    Path val;
    val.addCentredArc (c.x, c.y, arcR, arcR, 0.f, jmin (a0, angle), jmax (a0, angle), true);
    if (std::abs (angle - a0) > 0.001f)
    {
        g.setColour (accent.withAlpha (on ? 0.25f : 0.1f));
        g.strokePath (val, PathStrokeType (7.f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (on ? accent : pal::dim);
        g.strokePath (val, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    const float br = arcR - 6.f;
    ColourGradient grad (pal::panelHi.brighter (0.25f), c.x, c.y - br, pal::bg, c.x, c.y + br, false);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - br, c.y - br, br * 2, br * 2);
    g.setColour (pal::line.brighter (0.2f));
    g.drawEllipse (c.x - br, c.y - br, br * 2, br * 2, 1.f);

    Path p;
    p.startNewSubPath (0.f, -br + 3.f);
    p.lineTo (0.f, -br * 0.35f);
    g.setColour (on ? accent : pal::dim);
    g.strokePath (p, PathStrokeType (2.4f, PathStrokeType::curved, PathStrokeType::rounded),
                  AffineTransform::rotation (angle).translated (c.x, c.y));

    if (s.hasKeyboardFocus (false))
    {
        g.setColour (accent.withAlpha (0.6f));
        g.drawEllipse (c.x - r, c.y - r, r * 2, r * 2, 1.f);
    }
}

void DgLookAndFeel::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float sliderPos, float minPos,
                                      float maxPos, Slider::SliderStyle style, Slider& s)
{
    if (style != Slider::LinearBar)
    {
        LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, sliderPos, minPos, maxPos, style, s);
        return;
    }
    auto r = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (0.5f);
    g.setColour (pal::panelHi);
    g.fillRoundedRectangle (r, 5.f);
    auto fill = r.withRight (jlimit (r.getX(), r.getRight(), sliderPos));
    g.setColour (s.findColour (Slider::rotarySliderFillColourId).withAlpha (0.3f));
    g.fillRoundedRectangle (fill, 5.f);
    g.setColour (pal::line);
    g.drawRoundedRectangle (r, 5.f, 1.f);
    g.setColour (pal::text);
    g.setFont (uiFont (12.5f, true));
    g.drawText (s.getTextFromValue (s.getValue()), r.toNearestInt(), Justification::centred, true);   // already includes the suffix
}

void DgLookAndFeel::drawButtonBackground (Graphics& g, Button& b, const Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (0.5f);
    const bool on = b.getToggleState();
    Colour accent = b.findColour (TextButton::buttonOnColourId, false);
    if (accent == Colour()) accent = pal::amber;
    Colour fill = on ? accent : pal::panelHi;
    if (! b.isEnabled()) fill = pal::panel;
    if (over && b.isEnabled()) fill = fill.brighter (0.15f);
    if (down) fill = fill.darker (0.2f);
    g.setColour (fill);
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (on ? accent.brighter (0.3f) : pal::line);
    g.drawRoundedRectangle (r, 5.f, 1.f);
    if (b.hasKeyboardFocus (false))
    {
        g.setColour (pal::amber.withAlpha (0.7f));
        g.drawRoundedRectangle (r.expanded (1.5f), 6.f, 1.2f);
    }
}

void DgLookAndFeel::drawButtonText (Graphics& g, TextButton& b, bool, bool)
{
    g.setFont (getTextButtonFont (b, b.getHeight()));
    g.setColour (b.getToggleState() ? pal::bg : pal::text.withAlpha (b.isEnabled() ? 1.f : 0.35f));
    g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 0), Justification::centred, 1);
}

void DgLookAndFeel::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat();
    const bool on = b.getToggleState();
    Colour accent = b.findColour (ToggleButton::tickColourId);
    auto sw = r.removeFromLeft (30.f).withSizeKeepingCentre (28.f, 14.f);
    g.setColour (on ? accent.withAlpha (0.3f) : pal::bg);
    g.fillRoundedRectangle (sw, 7.f);
    g.setColour (on ? accent : pal::line);
    g.drawRoundedRectangle (sw, 7.f, 1.2f);
    const float kx = on ? sw.getRight() - 7.f : sw.getX() + 7.f;
    if (on) { g.setColour (accent.withAlpha (0.3f)); g.fillEllipse (kx - 8, sw.getCentreY() - 8, 16, 16); }
    g.setColour (on ? accent : pal::dim);
    g.fillEllipse (kx - 4.5f, sw.getCentreY() - 4.5f, 9, 9);
    g.setColour (over ? pal::text : pal::text.withAlpha (0.85f));
    g.setFont (uiFont (12.5f, true));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (5.f), Justification::centredLeft, true);
    if (b.hasKeyboardFocus (false))
    {
        g.setColour (pal::amber.withAlpha (0.6f));
        g.drawRoundedRectangle (b.getLocalBounds().toFloat().reduced (0.5f), 4.f, 1.f);
    }
}

void DgLookAndFeel::drawComboBox (Graphics& g, int w, int h, bool down, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (down ? pal::panelHi.brighter (0.1f) : pal::panelHi);
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (box.hasKeyboardFocus (false) ? pal::amber : pal::line);
    g.drawRoundedRectangle (r, 5.f, 1.f);
    Path a;
    const float cx = (float) w - 12.f, cy = (float) h * 0.5f;
    a.addTriangle (cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
    g.setColour (pal::amber);
    g.fillPath (a);
}

void DgLookAndFeel::drawTooltip (Graphics& g, const String& text, int w, int h)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h);
    g.setColour (pal::panelHi);
    g.fillRoundedRectangle (r.reduced (0.5f), 5.f);
    g.setColour (pal::amber.withAlpha (0.8f));
    g.drawRoundedRectangle (r.reduced (0.5f), 5.f, 1.f);
    AttributedString as;
    as.setJustification (Justification::centredLeft);
    as.append (text, uiFont (12.5f), pal::text);
    TextLayout tl;
    tl.createLayout (as, (float) w - 16.f);
    tl.draw (g, r.reduced (8.f, 4.f));
}

Rectangle<int> DgLookAndFeel::getTooltipBounds (const String& text, Point<int> pos, Rectangle<int> parent)
{
    AttributedString as;
    as.append (text, uiFont (12.5f));
    TextLayout tl;
    tl.createLayout (as, 300.f);
    const int w = (int) std::ceil (tl.getWidth()) + 18, h = (int) std::ceil (tl.getHeight()) + 10;
    return Rectangle<int> (pos.x > parent.getCentreX() ? pos.x - w - 12 : pos.x + 14,
                           pos.y > parent.getCentreY() ? pos.y - h - 6 : pos.y + 20, w, h)
           .constrainedWithin (parent);
}

//==============================================================================
void Section::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (pal::panel);
    g.fillRoundedRectangle (r, 8.f);
    g.setColour (pal::line);
    g.drawRoundedRectangle (r, 8.f, 1.f);
    g.setColour (accent);
    g.fillRoundedRectangle (10.f, 8.f, 3.f, 11.f, 1.5f);
    g.setFont (uiFont (11.5f, true));
    g.setColour (pal::text.withAlpha (0.9f));
    g.drawText (title.toUpperCase(), 18, 5, getWidth() - 24, 16, Justification::centredLeft);
}

void Caption::paint (Graphics& g)
{
    g.setColour (pal::dim);
    g.setFont (uiFont (10.f, true));
    g.drawText (text.toUpperCase(), getLocalBounds(), Justification::centredLeft, true);
}

//==============================================================================
void Knob::init (Colour accent)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, true, 0, 0);
    slider.setColour (Slider::rotarySliderFillColourId, accent);
    slider.setMouseDragSensitivity (180);
    slider.setScrollWheelEnabled (true);
    addAndMakeVisible (slider);
    slider.onValueChange = [this] { repaint(); };
}

Knob::Knob (AudioProcessorValueTreeState& apvts, const String& id, const String& cap,
            std::function<String (double)> fmt, Colour accent)
    : caption (cap), format (std::move (fmt))
{
    init (accent);
    if (auto* p = findParam (apvts, id))
    {
        attachment = std::make_unique<SliderParameterAttachment> (*p, slider);
        slider.setDoubleClickReturnValue (true, (double) p->convertFrom0to1 (p->getDefaultValue()));
    }
}

Knob::Knob (const String& cap, double minV, double maxV, double defaultV,
            std::function<String (double)> fmt, Colour accent)
    : caption (cap), format (std::move (fmt))
{
    init (accent);
    slider.setRange (minV, maxV, 0.0);
    slider.setValue (defaultV, dontSendNotification);
    slider.setDoubleClickReturnValue (true, defaultV);
}

void Knob::setHelp (const String& name, const String& text)
{
    slider.setTooltip (name + ": " + text);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (12);
    r.removeFromBottom (13);
    const int d = jmin (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (d, d));
}

void Knob::paint (Graphics& g)
{
    auto r = getLocalBounds();
    g.setColour (pal::dim);
    g.setFont (uiFont (10.5f, true));
    g.drawText (caption.toUpperCase(), r.removeFromTop (12), Justification::centred, true);
    const double v = slider.getValue();
    g.setColour (pal::text);
    g.setFont (uiFont (11.5f));
    g.drawText (format ? format (v) : slider.getTextFromValue (v), r.removeFromBottom (13), Justification::centred, true);
}

//==============================================================================
ChoiceButtons::ChoiceButtons (AudioProcessorValueTreeState& apvts, const String& id, StringArray labels,
                              int columns, std::vector<int> intValues, Colour acc)
    : names (std::move (labels)), values (std::move (intValues)), cols (jmax (1, columns)), accent (acc)
{
    setWantsKeyboardFocus (true);
    param = findParam (apvts, id);
    if (param == nullptr) return;
    if (auto* c = dynamic_cast<AudioParameterChoice*> (param))
    {
        isChoice = true;
        if (names.size() != c->choices.size())
            names = c->choices;
    }
    attachment = std::make_unique<ParameterAttachment> (*param, [this] (float v)
    {
        int idx = 0;
        if (isChoice) idx = roundToInt (v);
        else if (! values.empty())
        {
            int best = 1 << 30;
            const int iv = (int) std::lround (v);
            for (size_t i = 0; i < values.size(); ++i)
                if (std::abs (values[i] - iv) < best) { best = std::abs (values[i] - iv); idx = (int) i; }
        }
        else idx = roundToInt (v) - (int) param->getNormalisableRange().start;
        selected = jlimit (0, jmax (0, names.size() - 1), idx);
        repaint();
    });
    attachment->sendInitialUpdate();
}

float ChoiceButtons::realValueFor (int i) const
{
    if (isChoice) return (float) i;
    if (! values.empty()) return (float) values[(size_t) jlimit (0, (int) values.size() - 1, i)];
    return param->getNormalisableRange().start + (float) i;
}

void ChoiceButtons::select (int i)
{
    i = jlimit (0, jmax (0, names.size() - 1), i);
    if (attachment != nullptr)
        attachment->setValueAsCompleteGesture (realValueFor (i));
}

Rectangle<float> ChoiceButtons::cellBounds (int i) const
{
    const int rows = jmax (1, (names.size() + cols - 1) / cols);
    const float gap = 4.f;
    const float cw = ((float) getWidth() - gap * (float) (cols - 1)) / (float) cols;
    const float ch = ((float) getHeight() - gap * (float) (rows - 1)) / (float) rows;
    return { (float) (i % cols) * (cw + gap), (float) (i / cols) * (ch + gap), cw, ch };
}

int ChoiceButtons::indexAt (Point<int> p) const
{
    for (int i = 0; i < names.size(); ++i)
        if (cellBounds (i).expanded (2.f).contains (p.toFloat())) return i;
    return -1;
}

void ChoiceButtons::mouseMove (const MouseEvent& e) { hover = indexAt (e.getPosition()); repaint(); }
void ChoiceButtons::mouseDown (const MouseEvent& e)
{
    const int i = indexAt (e.getPosition());
    if (i >= 0) select (i);
    grabKeyboardFocus();
}

bool ChoiceButtons::keyPressed (const KeyPress& k)
{
    // Left/Right are left free for the editor's previous/next preset shortcut.
    if (k == KeyPress::upKey)   { select (selected - 1); return true; }
    if (k == KeyPress::downKey) { select (selected + 1); return true; }
    return false;
}

void ChoiceButtons::paint (Graphics& g)
{
    for (int i = 0; i < names.size(); ++i)
    {
        auto r = cellBounds (i);
        const bool sel = i == selected;
        Colour fill = sel ? accent : pal::panelHi;
        if (i == hover) fill = fill.brighter (0.18f);
        if (sel) { g.setColour (accent.withAlpha (0.18f)); g.fillRoundedRectangle (r.expanded (1.5f), 7.f); }
        g.setColour (fill);
        g.fillRoundedRectangle (r, 5.f);
        g.setColour (sel ? accent.brighter (0.4f) : pal::line);
        g.drawRoundedRectangle (r.reduced (0.5f), 5.f, 1.f);
        g.setColour (sel ? pal::bg : pal::text);
        g.setFont (uiFont (12.f, true));
        g.drawText (names[i], r.toNearestInt(), Justification::centred, true);
    }
    if (hasKeyboardFocus (false))
    {
        g.setColour (pal::amber.withAlpha (0.5f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (0.5f), 6.f, 1.f);
    }
}

//==============================================================================
ChoiceCombo::ChoiceCombo (AudioProcessorValueTreeState& apvts, const String& id)
{
    if (auto* c = dynamic_cast<AudioParameterChoice*> (findParam (apvts, id)))
    {
        addItemList (c->choices, 1);
        attachment = std::make_unique<ComboBoxParameterAttachment> (*c, *this);
    }
}

ParamToggle::ParamToggle (AudioProcessorValueTreeState& apvts, const String& id, const String& label, Colour accent)
{
    setButtonText (label);
    setColour (ToggleButton::tickColourId, accent);
    if (auto* p = findParam (apvts, id))
        attachment = std::make_unique<ButtonParameterAttachment> (*p, *this);
}

void DiceButton::paintButton (Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? pal::violet.darker (0.3f) : (over ? pal::violet.brighter (0.15f) : pal::violet));
    g.fillRoundedRectangle (r, 5.f);
    auto die = r.withSizeKeepingCentre (16.f, 16.f).withX (r.getX() + 8.f);
    g.setColour (pal::bg);
    g.fillRoundedRectangle (die, 3.f);
    g.setColour (pal::violet);
    for (auto [px, py] : { std::pair<float, float> { 0.28f, 0.28f }, { 0.72f, 0.28f }, { 0.5f, 0.5f },
                           { 0.28f, 0.72f }, { 0.72f, 0.72f } })
        g.fillEllipse (die.getX() + die.getWidth() * px - 1.5f, die.getY() + die.getHeight() * py - 1.5f, 3.f, 3.f);
    g.setColour (pal::bg);
    g.setFont (uiFont (12.f, true));
    g.drawText (text, getLocalBounds().withTrimmedLeft (28), Justification::centredLeft, true);
    if (hasKeyboardFocus (false))
    {
        g.setColour (pal::text);
        g.drawRoundedRectangle (r.expanded (1.f), 6.f, 1.f);
    }
}

void HelpBar::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (pal::panel);
    g.fillRoundedRectangle (r.reduced (0.5f), 6.f);
    g.setColour (pal::line);
    g.drawRoundedRectangle (r.reduced (0.5f), 6.f, 1.f);
    auto t = getLocalBounds().reduced (12, 0);
    g.setColour (pal::amber);
    g.setFont (uiFont (12.5f, true));
    const int tw = title.isEmpty() ? 0 : (int) std::ceil (GlyphArrangement::getStringWidth (uiFont (12.5f, true), title)) + 12;
    g.drawText (title, t.removeFromLeft (tw), Justification::centredLeft, true);
    g.setColour (pal::text.withAlpha (0.9f));
    g.setFont (uiFont (12.5f));
    g.drawFittedText (text, t, Justification::centredLeft, 2, 0.9f);
}

} // namespace dgui
