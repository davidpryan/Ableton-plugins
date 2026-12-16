#include "Chrome.h"

namespace tessera::ui
{

//==============================================================================
void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool en = isEnabled();
    g.setColour ((down ? col::panelHi.darker (0.2f) : (over ? col::panelHi : col::panel)).withMultipliedAlpha (en ? 1.0f : 0.5f));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (hasKeyboardFocus (false) ? col::accent : (getToggleState() ? col::accent : col::edge));
    g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    const auto c = r.getCentre();
    juce::Path p;
    g.setColour ((getToggleState() ? col::accent : col::text).withMultipliedAlpha (en ? 0.95f : 0.35f));
    const juce::PathStrokeType st (1.7f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    switch (icon)
    {
        case Icon::Undo:
        case Icon::Redo:
        {
            const float s = icon == Icon::Undo ? 1.0f : -1.0f;
            p.addCentredArc (c.x, c.y + 1.0f, 5.5f, 5.0f, 0.0f, s * 0.0f + (s > 0 ? -1.2f : 1.2f), s > 0 ? 2.2f : -2.2f, true);
            juce::Path head; head.addTriangle (c.x - s * 6.5f, c.y - 3.5f, c.x - s * 2.0f, c.y - 6.5f, c.x - s * 2.0f, c.y - 0.5f);
            g.strokePath (p, st); g.fillPath (head);
            break;
        }
        case Icon::Prev: p.startNewSubPath (c.x + 2.5f, c.y - 5.0f); p.lineTo (c.x - 2.5f, c.y); p.lineTo (c.x + 2.5f, c.y + 5.0f); g.strokePath (p, st); break;
        case Icon::Next: p.startNewSubPath (c.x - 2.5f, c.y - 5.0f); p.lineTo (c.x + 2.5f, c.y); p.lineTo (c.x - 2.5f, c.y + 5.0f); g.strokePath (p, st); break;
        case Icon::Help: g.setFont (uiFont (16.0f, true)); g.drawText ("?", getLocalBounds(), juce::Justification::centred); break;
        case Icon::Save: break;
        case Icon::Close: p.startNewSubPath (c.x - 4, c.y - 4); p.lineTo (c.x + 4, c.y + 4); p.startNewSubPath (c.x + 4, c.y - 4); p.lineTo (c.x - 4, c.y + 4); g.strokePath (p, st); break;
    }
}

void TabButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat();
    const bool on = getToggleState();
    if (on) { g.setColour (col::accent.withAlpha (0.14f)); g.fillRoundedRectangle (r.reduced (0.0f, 6.0f), 6.0f); }
    else if (over || down) { g.setColour (col::panelHi.withAlpha (0.6f)); g.fillRoundedRectangle (r.reduced (0.0f, 6.0f), 6.0f); }
    g.setColour (on ? col::text : col::textDim);
    g.setFont (uiFont (12.5f, true));
    g.drawText (getButtonText(), r, juce::Justification::centred);
    if (on) { g.setColour (col::accent); g.fillRoundedRectangle (r.getX() + 10.0f, r.getBottom() - 9.0f, r.getWidth() - 20.0f, 2.5f, 1.2f); }
    if (hasKeyboardFocus (false)) { g.setColour (col::accent.withAlpha (0.6f)); g.drawRoundedRectangle (r.reduced (1.0f, 6.0f), 6.0f, 1.0f); }
}

//==============================================================================
class Header::PresetDisplay : public juce::Component, public juce::SettableTooltipClient
{
public:
    PresetDisplay (UiContext& c, Header& h) : ctx (c), header (h) { setTooltip (help::forTopic ("presets")); setMouseCursor (juce::MouseCursor::PointingHandCursor); setWantsKeyboardFocus (true); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (over ? col::panelHi : col::field);
        g.fillRoundedRectangle (r, 6.0f);
        g.setColour (header.browserOpen ? col::accent : (hasKeyboardFocus (false) ? col::accent : col::edge));
        g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        auto& pm = ctx.proc.getPresetManager();
        g.setColour (col::textDim);
        g.setFont (uiFont (10.5f, true));
        g.drawText (pm.getCurrentCategory().toUpperCase(), r.withTrimmedLeft (12.0f).withHeight (18.0f).translated (0.0f, 4.0f), juce::Justification::centredLeft);
        g.setColour (col::text);
        g.setFont (uiFont (15.0f, true));
        g.drawText (pm.getCurrentName(), r.withTrimmedLeft (12.0f).withTrimmedRight (26.0f).withTrimmedTop (18.0f).withTrimmedBottom (3.0f), juce::Justification::centredLeft, true);
        juce::Path p;
        const float cx = r.getRight() - 16.0f, cy = r.getCentreY();
        p.addTriangle (cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
        g.setColour (col::textDim); g.fillPath (p);
    }
    void mouseEnter (const juce::MouseEvent&) override { over = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { over = false; repaint(); }
    void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition()) && header.onPresetClick) header.onPresetClick(); }
    bool keyPressed (const juce::KeyPress& k) override { if (k == juce::KeyPress::returnKey || k == juce::KeyPress::spaceKey) { if (header.onPresetClick) header.onPresetClick(); return true; } return false; }
private:
    UiContext& ctx; Header& header; bool over = false;
};

class Header::ABButton : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit ABButton (UiContext& c) : ctx (c) { setTooltip (help::forTopic ("ab")); setMouseCursor (juce::MouseCursor::PointingHandCursor); setWantsKeyboardFocus (true); }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (col::field); g.fillRoundedRectangle (r, 6.0f);
        const int act = ctx.proc.getPresetManager().getActiveAB();
        for (int i = 0; i < 2; ++i)
        {
            auto seg = r.reduced (3.0f).withWidth ((r.getWidth() - 6.0f) * 0.5f).translated ((float) i * (r.getWidth() - 6.0f) * 0.5f, 0.0f);
            if (i == act) { g.setColour (col::accent); g.fillRoundedRectangle (seg, 4.0f); }
            g.setColour (i == act ? juce::Colours::black : col::textDim);
            g.setFont (uiFont (13.0f, true));
            g.drawText (i == 0 ? "A" : "B", seg, juce::Justification::centred);
        }
        g.setColour (hasKeyboardFocus (false) ? col::accent : col::edge); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
    }
    void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition())) { ctx.proc.getPresetManager().switchAB(); repaint(); } }
    bool keyPressed (const juce::KeyPress& k) override { if (k == juce::KeyPress::returnKey || k == juce::KeyPress::spaceKey) { ctx.proc.getPresetManager().switchAB(); repaint(); return true; } return false; }
private:
    UiContext& ctx;
};

Header::Header (UiContext& c)
    : Animated (c.hub, *this), ctx (c), scope (c), meter (c), quality (c, PID::quality), master (c, PID::masterVolume, "Master")
{
    presetDisplay = std::make_unique<PresetDisplay> (c, *this);
    ab = std::make_unique<ABButton> (c);
    const char* names[4] = { "SYNTH", "MOD MATRIX", "FX", "VOICE / ARP" };
    for (int i = 0; i < 4; ++i)
    {
        tabs[(size_t) i] = std::make_unique<TabButton> (names[i]);
        tabs[(size_t) i]->onClick = [this, i] { if (onTab) onTab (i); };
        addAndMakeVisible (*tabs[(size_t) i]);
    }
    prev.onClick = [this] { ctx.proc.getPresetManager().previous(); repaint(); };
    next.onClick = [this] { ctx.proc.getPresetManager().next(); repaint(); };
    save.setTooltip ("Save the current sound as a preset.");
    save.onClick = [this] { if (ctx.openPresetBrowser) ctx.openPresetBrowser (true); };
    undo.onClick = [this] { ctx.proc.getUndoManager().undo(); };
    redo.onClick = [this] { ctx.proc.getUndoManager().redo(); };
    help.setClickingTogglesState (true);
    help.onClick = [this] { if (onHelp) onHelp(); };
    master.setTooltip (help::tooltipFor (PID::masterVolume));
    scope.setTooltip (help::forTopic ("scope"));
    quality.setTooltip (help::tooltipFor (PID::quality));
    for (auto* child : std::initializer_list<juce::Component*> { presetDisplay.get(), ab.get(), &prev, &next, &undo, &redo, &help, &save, &scope, &meter, &quality, &master, &qualityCap })
        addAndMakeVisible (child);
    setActiveTab (0);
}

Header::~Header() = default;

void Header::setActiveTab (int t)
{
    for (int i = 0; i < 4; ++i) tabs[(size_t) i]->setToggleState (i == t, juce::dontSendNotification);
}

void Header::resized()
{
    auto r = getLocalBounds();
    const int cy = r.getCentreY();
    auto place = [&] (juce::Component& c, int x, int w, int h) { c.setBounds (x, cy - h / 2, w, h); };
    place (prev, 160, 24, 32);
    place (*presetDisplay, 188, 236, 40);
    place (next, 428, 24, 32);
    place (save, 458, 44, 28);
    place (*ab, 512, 56, 32);
    place (undo, 578, 28, 28); place (redo, 610, 28, 28);
    const int widths[4] = { 72, 104, 46, 100 };
    int x = 656;
    for (int i = 0; i < 4; ++i) { tabs[(size_t) i]->setBounds (x, 0, widths[i], r.getHeight()); x += widths[i] + 4; }
    place (scope, 990, 70, 38);
    place (meter, 1066, 18, 38);
    voicesArea = { 1090, cy - 16, 38, 32 };
    qualityCap.setBounds (1134, cy - 20, 60, 12);
    quality.setBounds (1134, cy - 7, 68, 24);
    master.setBounds (1208, 5, 42, r.getHeight() - 8);
    place (help, 1254, 22, 28);
}

void Header::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setGradientFill (juce::ColourGradient (col::panelHi.darker (0.1f), 0, 0, col::panel.darker (0.2f), 0, r.getBottom(), false));
    g.fillRect (r);
    g.setColour (col::edge);
    g.fillRect (0.0f, r.getBottom() - 1.0f, r.getWidth(), 1.0f);
    // logo
    drawTileGlyph (g, juce::Rectangle<float> (28.0f, 28.0f).withCentre ({ 30.0f, r.getCentreY() }));
    g.setColour (col::text);
    g.setFont (uiFont (19.0f, true).withExtraKerningFactor (0.14f));
    g.drawText ("TESSERA", juce::Rectangle<float> (52.0f, r.getCentreY() - 14.0f, 120.0f, 20.0f), juce::Justification::centredLeft);
    g.setColour (col::accent);
    g.setFont (uiFont (9.5f, true).withExtraKerningFactor (0.18f));
    g.drawText ("WAVETABLE SYNTH", juce::Rectangle<float> (53.0f, r.getCentreY() + 5.0f, 110.0f, 12.0f), juce::Justification::centredLeft);
    // voices
    g.setColour (col::textFaint); g.setFont (uiFont (9.0f, true));
    g.drawText ("VOICES", voicesArea.withHeight (12), juce::Justification::centred);
    g.setColour (col::text); g.setFont (uiFont (17.0f, true));
    g.drawText (juce::String (ctx.proc.getEngine().activeVoiceCount.load (std::memory_order_relaxed)), voicesArea.withTrimmedTop (12), juce::Justification::centred);
}

void Header::tick()
{
    const int v = ctx.proc.getEngine().activeVoiceCount.load (std::memory_order_relaxed);
    if (v != lastVoices) { lastVoices = v; repaint (voicesArea); }
    auto& um = ctx.proc.getUndoManager();
    const int st = (um.canUndo() ? 1 : 0) | (um.canRedo() ? 2 : 0);
    if (st != lastUndo) { lastUndo = st; undo.setEnabled (um.canUndo()); redo.setEnabled (um.canRedo()); }
    presetDisplay->repaint();
    ab->repaint();
}

//==============================================================================
WheelStrip::WheelStrip (UiContext& c, bool isPitch) : Animated (c.hub, *this), ctx (c), pitch (isPitch)
{
    setTooltip (pitch ? "Pitch bend wheel. Springs back to the centre when released." : "Mod wheel (MIDI CC1). Drag up for more modulation.");
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
}

void WheelStrip::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (col::field); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (col::edge); g.drawRoundedRectangle (r.reduced (0.5f), 5.0f, 1.0f);
    const float h = r.getHeight() - 10.0f;
    const float norm = pitch ? (value + 1.0f) * 0.5f : value;
    const float y = r.getBottom() - 5.0f - norm * h;
    if (pitch) { g.setColour (col::edgeHi); g.fillRect (r.getX() + 4.0f, r.getCentreY() - 0.5f, r.getWidth() - 8.0f, 1.0f); }
    auto thumb = juce::Rectangle<float> (r.getX() + 3.0f, y - 4.0f, r.getWidth() - 6.0f, 8.0f);
    g.setColour (pitch ? col::accent : modSourceColour (ModSource::ModWheel));
    g.fillRoundedRectangle (thumb, 3.0f);
    g.setColour (col::textFaint); g.setFont (uiFont (8.5f, true));
    g.drawText (pitch ? "PB" : "MW", r.withHeight (12.0f).translated (0, 1), juce::Justification::centred);
}

void WheelStrip::setFromMouse (const juce::MouseEvent& e)
{
    dragging = true;
    const float norm = juce::jlimit (0.0f, 1.0f, 1.0f - ((float) e.y - 5.0f) / juce::jmax (1.0f, (float) getHeight() - 10.0f));
    value = pitch ? norm * 2.0f - 1.0f : norm;
    if (pitch && std::abs (value) < 0.04f) value = 0.0f;
    send(); repaint();
}

void WheelStrip::send()
{
    if (pitch)
    {
        const int v = juce::jlimit (0, 16383, juce::roundToInt ((value + 1.0f) * 8191.5f));
        if (v == lastSent) return;
        lastSent = v;
        ctx.proc.addUiMidiMessage (juce::MidiMessage::pitchWheel (1, v));
    }
    else
    {
        const int v = juce::jlimit (0, 127, juce::roundToInt (value * 127.0f));
        if (v == lastSent) return;
        lastSent = v;
        ctx.proc.addUiMidiMessage (juce::MidiMessage::controllerEvent (1, 1, v));
    }
}

void WheelStrip::mouseUp (const juce::MouseEvent&)
{
    dragging = false;
    if (pitch) { value = 0.0f; send(); repaint(); }
}

void WheelStrip::tick()
{
    if (! pitch && ! dragging)
    {
        const float v = ctx.proc.getEngine().sourceDisplay[(size_t) ModSource::ModWheel].load (std::memory_order_relaxed);
        if (std::abs (v - value) > 0.01f) { value = juce::jlimit (0.0f, 1.0f, v); repaint(); }
    }
}

KeyboardBar::KeyboardBar (UiContext& c)
    : ctx (c), pitchWheel (c, true), modWheel (c, false),
      keyboard (c.proc.getKeyboardState(), juce::MidiKeyboardComponent::horizontalKeyboard)
{
    keyboard.setScrollButtonsVisible (false);
    keyboard.setAvailableRange (24, 108);
    keyboard.setMidiChannel (1);
    keyboard.setVelocity (0.75f, true);
    keyboard.setColour (juce::MidiKeyboardComponent::whiteNoteColourId, juce::Colour (0xffd9e1e8));
    keyboard.setColour (juce::MidiKeyboardComponent::blackNoteColourId, juce::Colour (0xff141920));
    keyboard.setColour (juce::MidiKeyboardComponent::keySeparatorLineColourId, juce::Colour (0xff7b8794));
    keyboard.setColour (juce::MidiKeyboardComponent::mouseOverKeyOverlayColourId, col::accent.withAlpha (0.25f));
    keyboard.setColour (juce::MidiKeyboardComponent::keyDownOverlayColourId, col::accent.withAlpha (0.8f));
    keyboard.setColour (juce::MidiKeyboardComponent::shadowColourId, juce::Colours::black.withAlpha (0.4f));
    keyboard.setColour (juce::MidiKeyboardComponent::textLabelColourId, juce::Colour (0xff5d6977));
    addAndMakeVisible (pitchWheel); addAndMakeVisible (modWheel); addAndMakeVisible (keyboard);
}

void KeyboardBar::resized()
{
    auto r = getLocalBounds().reduced (8, 4);
    pitchWheel.setBounds (r.removeFromLeft (28)); r.removeFromLeft (4);
    modWheel.setBounds (r.removeFromLeft (28)); r.removeFromLeft (8);
    keyboard.setBounds (r);
    keyboard.setKeyWidth ((float) r.getWidth() / 50.0f);
}

void KeyboardBar::paint (juce::Graphics& g)
{
    g.setColour (col::panel.darker (0.3f));
    g.fillRect (getLocalBounds());
    g.setColour (col::edge);
    g.fillRect (0, 0, getWidth(), 1);
}

//==============================================================================
void ValueBubble::showAt (const juce::String& t, juce::Rectangle<int> anchor, juce::Rectangle<int> limit)
{
    text = t;
    const int w = textWidth (uiFont (13.0f, true), t) + 20, h = 22;
    int y = anchor.getY() - h - 4;
    if (y < limit.getY()) y = anchor.getBottom() + 2;
    setBounds (juce::Rectangle<int> (w, h).withCentre ({ anchor.getCentreX(), 0 }).withY (y).constrainedWithin (limit));
    setVisible (true);
    toFront (false);
    repaint();
}

void ValueBubble::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colour (0xf2101419)); g.fillRoundedRectangle (r, 5.0f);
    g.setColour (col::accent); g.drawRoundedRectangle (r, 5.0f, 1.2f);
    g.setColour (col::text); g.setFont (uiFont (13.0f, true));
    g.drawText (text, r, juce::Justification::centred, true);
}

void ExplainBubble::showFor (const juce::String& t, const juce::String& body, juce::Rectangle<int> anchor, juce::Rectangle<int> limit)
{
    title = t; text = body;
    juce::AttributedString as;
    as.append (body, uiFont (12.5f), col::text);
    juce::TextLayout tl;
    tl.createLayout (as, 300.0f);
    const int w = 340, h = (int) tl.getHeight() + 56;
    int y = anchor.getY() - h - 8;
    if (y < limit.getY() + 4) y = anchor.getBottom() + 8;
    setBounds (juce::Rectangle<int> (w, h).withX (anchor.getCentreX() - w / 2).withY (y).constrainedWithin (limit.reduced (4)));
    setVisible (true);
    toFront (false);
    startTimer (14000);
    repaint();
}

void ExplainBubble::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colour (0xf5171d24)); g.fillRoundedRectangle (r, 8.0f);
    g.setColour (col::accent); g.drawRoundedRectangle (r, 8.0f, 1.3f);
    g.setColour (col::accent); g.setFont (uiFont (13.5f, true));
    g.drawText (title, 16, 10, getWidth() - 32, 20, juce::Justification::centredLeft, true);
    juce::AttributedString as;
    as.append (text, uiFont (12.5f), col::text);
    as.setJustification (juce::Justification::topLeft);
    as.draw (g, juce::Rectangle<float> (16.0f, 34.0f, (float) getWidth() - 32.0f, (float) getHeight() - 44.0f));
    g.setColour (col::textFaint); g.setFont (uiFont (9.5f));
    g.drawText ("click to dismiss", getLocalBounds().reduced (10, 4), juce::Justification::bottomRight);
}

void HintBar::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xf0123a38)); g.fillRect (r);
    g.setColour (col::accent); g.fillRect (r.withHeight (1.5f));
    g.setColour (col::accent); g.setFont (uiFont (11.0f, true));
    g.drawText ("HELP", r.withTrimmedLeft (14.0f).withWidth (50.0f), juce::Justification::centredLeft);
    g.setColour (col::text); g.setFont (uiFont (12.5f));
    g.drawText (text.isEmpty() ? juce::String ("Move the mouse over any control to see what it does. Right-click a knob and choose \"Explain this control\" for details.") : text,
                r.withTrimmedLeft (64.0f).withTrimmedRight (10.0f), juce::Justification::centredLeft, true);
}

} // namespace tessera::ui
