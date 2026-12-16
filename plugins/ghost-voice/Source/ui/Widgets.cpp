#include "Widgets.h"

namespace gv::ui
{
// ------------------------------------------------------------------ helpers
void drawLogo (juce::Graphics& g, juce::Rectangle<float> r)
{
    static const juce::Path ghost = ghostPath();
    auto t = juce::AffineTransform::scale (r.getWidth(), r.getHeight()).translated (r.getX(), r.getY());
    juce::Path p (ghost);
    p.applyTransform (t);
    g.setColour (col::cyan.withAlpha (0.12f));
    g.fillPath (p, juce::AffineTransform::translation (0, 0));
    g.setColour (col::cyan.withAlpha (0.2f));
    g.strokePath (p, juce::PathStrokeType (r.getWidth() * 0.16f));
    juce::ColourGradient gr (juce::Colour (0xfff0fbff), r.getX(), r.getY(), col::violet.brighter (0.2f), r.getRight(), r.getBottom(), false);
    g.setGradientFill (gr);
    g.fillPath (p);
}

void drawCard (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, juce::Colour accent)
{
    juce::ColourGradient gr (col::card.brighter (0.08f), r.getX(), r.getY(), col::card.darker (0.3f), r.getX(), r.getBottom(), false);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (col::cardEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.0f);
    g.setColour (accent.withAlpha (0.35f));
    g.drawLine (r.getX() + 14.0f, r.getY() + 0.8f, r.getX() + 90.0f, r.getY() + 0.8f, 1.5f);
    if (title.isNotEmpty())
    {
        g.setColour (col::dim);
        g.setFont (font (11.0f, true));
        g.drawText (title.toUpperCase(), r.withTrimmedLeft (16.0f).withHeight (20.0f).translated (0, 4.0f), juce::Justification::centredLeft);
    }
}

juce::String noteNameForHz (float hz, float* centsOut)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const float m = 69.0f + 12.0f * std::log2 (hz / 440.0f);
    const int n = juce::roundToInt (m);
    if (centsOut != nullptr) *centsOut = (m - (float) n) * 100.0f;
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 2 + (n < 0 ? -1 : 0));
}

// ------------------------------------------------------------------ Knob
Knob::Knob (APVTS& apvts, const char* id, const juce::String& cap, juce::Colour accent, std::atomic<float>* snap)
    : caption (cap), attachment (apvts, id, slider)
{
    slider.snapFlag = snap;
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
    slider.setMouseDragSensitivity (220);
    if (auto* prm = apvts.getParameter (id))   // the footer promises double-click to reset
        slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    slider.setTooltip (GhostVoiceProcessor::getHelpText (id));
    slider.addListener (this);
    slider.addMouseListener (this, false);
    addAndMakeVisible (slider);
    setHelpId (*this, id);
}
Knob::~Knob() { slider.removeListener (this); slider.removeMouseListener (this); }

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromBottom (18);
    const int s = juce::jmin (r.getWidth(), r.getHeight());
    slider.setBounds (r.withSizeKeepingCentre (s, s));
}

void Knob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().removeFromBottom (18);
    const bool showValue = hover || dragging;
    g.setFont (font (showValue ? 13.0f : 12.0f, showValue));
    g.setColour (showValue ? slider.findColour (juce::Slider::rotarySliderFillColourId) : col::dim);
    g.drawText (showValue ? slider.getTextFromValue (slider.getValue()) : caption, r, juce::Justification::centred, true);
}

void Knob::setActive (bool a)
{
    setEnabled (a);
    setAlpha (a ? 1.0f : 0.36f);
}

// ------------------------------------------------------------------ Segmented
Segmented::Segmented (APVTS& apvts, juce::UndoManager& um, const char* id, juce::Colour acc, float fs)
    : accent (acc), fontSize (fs),
      attachment (*apvts.getParameter (id), [this] (float v) { selected = juce::roundToInt (v); repaint(); }, &um),
      param (*apvts.getParameter (id))
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (&param)) items = c->choices;
    setTooltip (GhostVoiceProcessor::getHelpText (id));
    setHelpId (*this, id);
    attachment.sendInitialUpdate();
}

int Segmented::indexAt (int x) const
{
    return juce::jlimit (0, juce::jmax (0, items.size() - 1), x * items.size() / juce::jmax (1, getWidth()));
}

void Segmented::mouseDown (const juce::MouseEvent& e)
{
    if (isEnabled()) attachment.setValueAsCompleteGesture ((float) indexAt (e.x));
}

void Segmented::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colour (0xff0a0f24));
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (col::cardEdge);
    g.drawRoundedRectangle (r, 8.0f, 1.0f);
    const float w = r.getWidth() / (float) juce::jmax (1, items.size());
    for (int i = 0; i < items.size(); ++i)
    {
        auto cell = juce::Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (2.5f);
        const bool on = i == selected;
        if (on)
        {
            g.setColour (accent.withAlpha (0.2f));
            g.fillRoundedRectangle (cell.expanded (1.5f), 8.0f);
            juce::ColourGradient gr (accent.withAlpha (0.55f), cell.getX(), cell.getY(), accent.withAlpha (0.2f), cell.getX(), cell.getBottom(), false);
            g.setGradientFill (gr);
            g.fillRoundedRectangle (cell, 6.0f);
            g.setColour (accent);
            g.drawRoundedRectangle (cell, 6.0f, 1.2f);
        }
        else if (i == hoverIdx && isEnabled())
        {
            g.setColour (juce::Colours::white.withAlpha (0.06f));
            g.fillRoundedRectangle (cell, 6.0f);
        }
        g.setColour (on ? juce::Colours::white : col::dim);
        g.setFont (font (fontSize, on));
        g.drawText (items[i], cell, juce::Justification::centred, true);
    }
}

// ------------------------------------------------------------------ LabelledCombo
static APVTS& populate (APVTS& apvts, const char* id, juce::ComboBox& c)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (id)))
        c.addItemList (p->choices, 1);
    return apvts;
}

LabelledCombo::LabelledCombo (APVTS& apvts, const char* id, const juce::String& cap)
    : caption (cap), attachment (populate (apvts, id, combo), id, combo)
{
    combo.setTooltip (GhostVoiceProcessor::getHelpText (id));
    addAndMakeVisible (combo);
    setHelpId (*this, id);
}
void LabelledCombo::resized() { combo.setBounds (getLocalBounds().withTrimmedTop (16)); }
void LabelledCombo::paint (juce::Graphics& g)
{
    g.setColour (col::dim);
    g.setFont (font (11.0f, true));
    g.drawText (caption.toUpperCase(), getLocalBounds().removeFromTop (14).withTrimmedLeft (2), juce::Justification::centredLeft);
}

// ------------------------------------------------------------------ toggles
GhostToggle::GhostToggle (APVTS& apvts, const char* id, const juce::String& label, juce::Colour accent)
    : attachment (apvts, id, *this)
{
    setButtonText (label);
    getProperties().set ("accent", (int) accent.getARGB());
    setTooltip (GhostVoiceProcessor::getHelpText (id));
    setHelpId (*this, id);
    setClickingTogglesState (true);
}

FreezeButton::FreezeButton (APVTS& apvts, const char* id) : attachment (apvts, id, *this)
{
    setButtonText ("FREEZE");
    setTooltip (GhostVoiceProcessor::getHelpText (id));
    setHelpId (*this, id);
    setClickingTogglesState (true);
}

void FreezeButton::paintButton (juce::Graphics& g, bool hi, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (3.0f);
    const bool on = getToggleState();
    const float pulse = on ? 0.5f + 0.5f * std::sin (phase * juce::MathConstants<float>::twoPi) : 0.0f;
    auto ice = juce::Colour (0xff9ff4ff);
    if (on)
    {
        g.setColour (ice.withAlpha (0.10f + 0.12f * pulse));
        g.fillRoundedRectangle (r.expanded (3.0f), 18.0f);
    }
    juce::ColourGradient gr (on ? ice.withAlpha (0.45f) : juce::Colour (0xff1a2352), r.getX(), r.getY(),
                             on ? col::violet.withAlpha (0.35f) : juce::Colour (0xff0e1434), r.getX(), r.getBottom(), false);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (r, 16.0f);
    g.setColour (on ? ice : col::cardEdge.brighter (hi ? 0.4f : 0.0f));
    g.drawRoundedRectangle (r, 16.0f, down ? 3.0f : (on ? 2.2f : 1.3f));

    // crystal icon
    auto c = juce::Point<float> (r.getCentreX(), r.getY() + r.getHeight() * 0.40f);
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) * 0.24f;
    g.setColour (on ? juce::Colours::white : col::dim);
    for (int i = 0; i < 6; ++i)
    {
        const float a = juce::MathConstants<float>::pi / 3.0f * (float) i;
        auto tip = c + juce::Point<float> (std::cos (a), std::sin (a)) * rad;
        g.drawLine ({ c, tip }, 2.2f);
        auto mid = c + juce::Point<float> (std::cos (a), std::sin (a)) * rad * 0.62f;
        auto perp = juce::Point<float> (-std::sin (a), std::cos (a)) * rad * 0.22f;
        g.drawLine ({ mid - perp, mid + perp }, 1.5f);
    }
    g.setFont (font (15.0f, true));
    g.drawText (on ? "FROZEN" : "FREEZE", r.withTrimmedTop (r.getHeight() * 0.72f), juce::Justification::centred);
}

// ------------------------------------------------------------------ PitchDisplay
void PitchDisplay::update (const UiTelemetry& t, Mode m)
{
    const bool v = t.voiced.load();
    const float hz = t.detectedHz.load(), th = t.targetHz.load();
    const int mn = t.midiNote.load();
    midiMode = m == Mode::Midi;

    juce::String dn = "\xe2\x80\x94", tn = "\xe2\x80\x94";
    float c = 0.0f;
    const bool wasVoiced = voiced;
    if (v && hz > 20.0f) dn = noteNameForHz (hz, &c);
    if (midiMode && mn >= 0) tn = noteNameForHz (440.0f * std::pow (2.0f, ((float) mn - 69.0f) / 12.0f), nullptr);
    else if (v && th > 20.0f) tn = noteNameForHz (th, &targetCents);
    voiced = v && hz > 20.0f;
    haveTarget = tn != "\xe2\x80\x94";
    if (dn != detName || tn != targetName || std::abs (c - cents) > 0.4f || wasVoiced != voiced)
    {
        detName = dn; targetName = tn; cents = c;
        repaint();
    }
    const float ns = shownCents + (cents - shownCents) * 0.5f;
    if (std::abs (ns - shownCents) > 0.05f) { shownCents = ns; repaint(); }
}

void PitchDisplay::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff070b1c));
    g.fillRoundedRectangle (r, 10.0f);
    g.setColour (voiced ? col::cyan.withAlpha (0.55f) : col::cardEdge);
    g.drawRoundedRectangle (r.reduced (0.5f), 10.0f, 1.0f);

    auto top = r.reduced (10.0f, 8.0f);
    auto labels = top.removeFromTop (12.0f);
    g.setFont (font (10.0f, true));
    g.setColour (col::dim);
    g.drawText ("SUNG", labels.removeFromLeft (labels.getWidth() * 0.5f), juce::Justification::centredLeft);
    g.drawText (midiMode ? "MIDI" : "TARGET", labels, juce::Justification::centredRight);

    auto notes = top.removeFromTop (46.0f);
    auto left = notes.removeFromLeft (notes.getWidth() * 0.42f);
    auto right = notes.removeFromRight (notes.getWidth() * 0.72f);
    g.setFont (font (34.0f, true));
    g.setColour (voiced ? col::cyan : col::faint);
    g.drawText (detName, left, juce::Justification::centredLeft, false);
    g.setColour (haveTarget ? col::violet : col::faint);
    g.drawText (targetName, right, juce::Justification::centredRight, false);
    // arrow
    juce::Path arrow;
    auto ac = notes.getCentre();
    arrow.addArrow ({ ac.x - 6.0f, ac.y, ac.x + 8.0f, ac.y }, 2.0f, 8.0f, 6.0f);
    g.setColour (voiced ? col::dim : col::faint);
    g.fillPath (arrow);

    // cents meter
    auto bar = top.removeFromBottom (24.0f).reduced (2.0f, 0.0f);
    const float cy = bar.getY() + 6.0f;
    g.setColour (col::faint);
    for (int i = -5; i <= 5; ++i)
    {
        const float x = bar.getCentreX() + (float) i / 5.0f * bar.getWidth() * 0.5f;
        g.drawLine (x, cy - (i == 0 ? 5.0f : 3.0f), x, cy + (i == 0 ? 5.0f : 3.0f), i == 0 ? 1.6f : 1.0f);
    }
    if (voiced)
    {
        const float cc = juce::jlimit (-50.0f, 50.0f, shownCents);
        const float x = bar.getCentreX() + cc / 50.0f * bar.getWidth() * 0.5f;
        const bool inTune = std::abs (cc) < 8.0f;
        g.setColour ((inTune ? col::cyan : col::pink).withAlpha (0.3f));
        g.fillEllipse (x - 7.0f, cy - 7.0f, 14.0f, 14.0f);
        g.setColour (inTune ? col::cyan : col::pink);
        g.fillEllipse (x - 3.5f, cy - 3.5f, 7.0f, 7.0f);
    }
    g.setFont (font (11.0f));
    g.setColour (voiced ? col::text : col::faint);
    g.drawText (voiced ? (juce::String (shownCents >= 0 ? "+" : "") + juce::String (juce::roundToInt (shownCents)) + " cents")
                       : juce::String ("no voice detected"),
                bar.withTop (cy + 6.0f), juce::Justification::centred);
}

// ------------------------------------------------------------------ LevelMeter
void LevelMeter::push (float lin)
{
    const float db = juce::Decibels::gainToDecibels (lin, -60.0f);
    const float n = juce::jlimit (0.0f, 1.0f, (db + 60.0f) / 60.0f);
    level = n > level ? n : level * 0.88f + n * 0.12f - 0.004f;
    level = juce::jmax (0.0f, level);
    if (n >= hold) { hold = n; holdTicks = 45; }
    else if (holdTicks > 0) --holdTicks;
    else hold = juce::jmax (0.0f, hold - 0.012f);
    if (lin >= 0.999f) clip = true;
    repaint();
}

void LevelMeter::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto labelArea = r.removeFromBottom (16.0f);
    g.setFont (font (11.0f, true));
    g.setColour (col::dim);
    g.drawText (label, labelArea, juce::Justification::centred);
    auto bar = r.reduced (r.getWidth() * 0.22f, 2.0f);
    g.setColour (juce::Colour (0xff070b1c));
    g.fillRoundedRectangle (bar, 4.0f);
    const float h = bar.getHeight() * level;
    juce::ColourGradient gr (col::cyan, 0.0f, bar.getBottom(), col::pink, 0.0f, bar.getY(), false);
    gr.addColour (0.6, col::violet);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (bar.withTop (bar.getBottom() - h).reduced (1.0f, 0.0f), 3.0f);
    g.setColour (juce::Colour (0xff070b1c).withAlpha (0.8f));
    for (float y = bar.getY() + 4.0f; y < bar.getBottom(); y += 4.0f)
        g.drawLine (bar.getX(), y, bar.getRight(), y, 1.0f);
    g.setColour (col::text);
    g.fillRect (bar.getX() + 1.0f, bar.getBottom() - bar.getHeight() * hold - 1.0f, bar.getWidth() - 2.0f, 2.0f);
    g.setColour (clip ? col::pink : col::faint);
    g.fillRoundedRectangle (bar.getX(), bar.getY() - 1.0f, bar.getWidth(), 3.0f, 1.5f);
    g.setColour (col::cardEdge);
    g.drawRoundedRectangle (bar, 4.0f, 1.0f);
}

// ------------------------------------------------------------------ IconButton / SlotButton
void IconButton::paintButton (juce::Graphics& g, bool hi, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (juce::Colour (0xff141b40).brighter (down ? 0.3f : hi ? 0.12f : 0.0f));
    g.fillRoundedRectangle (r, 7.0f);
    const bool lit = icon == Help && getToggleState();
    g.setColour (lit ? col::cyan : col::cardEdge.brighter (hi ? 0.3f : 0.0f));
    g.drawRoundedRectangle (r, 7.0f, lit ? 1.6f : 1.0f);
    g.setColour (isEnabled() ? (lit ? col::cyan : col::text) : col::faint);
    auto c = r.getCentre();
    juce::Path p;
    const float s = juce::jmin (r.getWidth(), r.getHeight()) * 0.2f;
    switch (icon)
    {
        case Prev: p.addTriangle (c.x + s * 0.6f, c.y - s * 1.2f, c.x + s * 0.6f, c.y + s * 1.2f, c.x - s, c.y); g.fillPath (p); break;
        case Next: p.addTriangle (c.x - s * 0.6f, c.y - s * 1.2f, c.x - s * 0.6f, c.y + s * 1.2f, c.x + s, c.y); g.fillPath (p); break;
        case Undo: case Redo:
        {
            const float d = icon == Undo ? -1.0f : 1.0f;   // arrow points toward d
            juce::Path arc;
            arc.addCentredArc (c.x, c.y + s * 0.3f, s * 1.5f, s * 1.4f, 0.0f,
                               d < 0 ? -juce::MathConstants<float>::halfPi : juce::MathConstants<float>::halfPi * 0.0f,
                               d < 0 ? juce::MathConstants<float>::pi * 0.5f : juce::MathConstants<float>::pi * 0.5f, true);
            arc.clear();
            arc.startNewSubPath (c.x - d * s * 1.3f, c.y + s * 0.9f);
            arc.cubicTo (c.x - d * s * 1.6f, c.y - s * 1.3f, c.x + d * s * 1.2f, c.y - s * 1.6f, c.x + d * s * 1.3f, c.y + s * 0.2f);
            g.strokePath (arc, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            juce::Path head;
            const float hx = c.x + d * s * 1.3f, hy = c.y + s * 0.2f;
            head.addTriangle (hx - s * 0.9f, hy - s * 0.1f, hx + s * 0.9f, hy - s * 0.1f, hx, hy + s * 1.1f);
            g.fillPath (head);
            break;
        }
        case Help:
            g.setFont (font (r.getHeight() * 0.62f, true));
            g.drawText ("?", getLocalBounds(), juce::Justification::centred);
            break;
    }
}

void SlotButton::paintButton (juce::Graphics& g, bool hi, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    auto accent = col::violet;
    g.setColour (active ? accent.withAlpha (0.28f + flash * 0.5f) : juce::Colour (0xff141b40).brighter (down ? 0.3f : hi ? 0.12f : 0.0f));
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (active ? accent : col::cardEdge.brighter (hi ? 0.3f : 0.0f));
    g.drawRoundedRectangle (r, 7.0f, active ? 1.6f : 1.0f);
    g.setColour (active ? juce::Colours::white : col::dim);
    g.setFont (font (14.0f, true));
    g.drawText (getButtonText(), r, juce::Justification::centred);
    if (stored)
    {
        g.setColour (active ? juce::Colours::white : accent);
        g.fillEllipse (r.getRight() - 8.0f, r.getY() + 4.0f, 4.0f, 4.0f);
    }
}

void SlotButton::mouseDown (const juce::MouseEvent& e)
{
    longFired = false;
    startTimer (650);
    juce::Button::mouseDown (e);
}
void SlotButton::mouseUp (const juce::MouseEvent& e)
{
    const bool wasLong = longFired;
    if (! longFired) stopTimer();
    juce::Button::mouseUp (e);
    if (! wasLong && contains (e.getPosition()) && onRecall) onRecall();
}
void SlotButton::timerCallback()
{
    if (! longFired)
    {
        longFired = true;
        flash = 1.0f;
        if (onStore) onStore();
        startTimerHz (30);
        return;
    }
    flash -= 0.12f;
    if (flash <= 0.0f) { flash = 0.0f; stopTimer(); }
    repaint();
}
} // namespace gv::ui
