#include "PluginEditor.h"

static const juce::Colour bg1 (0xff12101f), bg2 (0xff231a3d), accent (0xff7de0ff), accent2 (0xffc77dff);

void FsLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.f);
    float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    float ang = a0 + pos * (a1 - a0);
    float th = juce::jmax (3.f, r * 0.12f);
    juce::Path track; track.addCentredArc (cx, cy, r - th, r - th, 0, a0, a1, true);
    g.setColour (juce::Colours::white.withAlpha (0.1f)); g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    float zero = s.getMinimum() < 0 ? (float) s.valueToProportionOfLength (0.0) : 0.f;
    float za = a0 + zero * (a1 - a0);
    juce::Path val; val.addCentredArc (cx, cy, r - th, r - th, 0, za, ang, true);
    g.setGradientFill (juce::ColourGradient (accent, cx - r, cy, accent2, cx + r, cy, false));
    g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    float ir = r - th * 2.2f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3a2f5e), cx, cy - ir, juce::Colour (0xff17122b), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -ir, 3.6f, ir * 0.45f, 1.5f);
    g.setColour (juce::Colours::white); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (accent.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

void FsLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.f);
    bool on = b.getToggleState();
    g.setColour (on ? accent.withAlpha (0.25f) : juce::Colours::white.withAlpha (0.06f)); g.fillRoundedRectangle (r, 6.f);
    g.setColour (on ? accent : juce::Colours::grey); g.drawRoundedRectangle (r, 6.f, 1.2f);
    g.setFont (13.f); g.drawText (b.getButtonText(), r, juce::Justification::centred);
}

juce::String FormantSpaceEditor::valueText (const juce::String& id) const
{
    // getCurrentValueAsText() leaves out the unit label (st, s, Hz, ms, dB): append it.
    auto* p = proc.apvts.getParameter (id);
    auto t = p->getCurrentValueAsText();
    return p->getLabel().isNotEmpty() ? t + " " + p->getLabel() : t;
}

void FormantSpaceEditor::timerCallback()
{
    repaint (meterArea);
    if (proc.currentPresetName != shownPresetName && ! presetBox.isPopupActive())
    {   // keep the preset box in sync when the host restores state or changes program
        shownPresetName = proc.currentPresetName;
        presetBox.setText (shownPresetName, juce::dontSendNotification);
    }
}

void FormantSpaceEditor::addKnob (Knob& k, const juce::String& id, const juce::String& title, const juce::String& tip, int)
{
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.s.setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
    k.s.setTooltip (tip); k.s.setPopupDisplayEnabled (false, false, this);
    k.s.setDoubleClickReturnValue (true, proc.apvts.getParameter (id)->convertFrom0to1 (proc.apvts.getParameter (id)->getDefaultValue()));
    k.s.onValueChange = [&k, this, id] { k.value.setText (valueText (id), juce::dontSendNotification); };
    k.name.setText (title, juce::dontSendNotification); k.name.setJustificationType (juce::Justification::centred);
    k.name.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f));
    k.value.setJustificationType (juce::Justification::centred); k.value.setColour (juce::Label::textColourId, accent);
    addAndMakeVisible (k.s); addAndMakeVisible (k.name); addAndMakeVisible (k.value);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    k.value.setText (valueText (id), juce::dontSendNotification);
    k.s.addMouseListener (this, false);
}

FormantSpaceEditor::FormantSpaceEditor (FormantSpaceProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    addKnob (depth, "depth", "DEPTH", "One-knob macro: scales the formant shift and the reverb amount together. Turn it up for the full vocal effect.");
    addKnob (formant, "formant", "FORMANT", "Shifts the vocal tract character without changing pitch. Up = smaller, brighter, more feminine. Down = bigger, darker.");
    addKnob (mix, "mix", "REVERB MIX", "How much of the lush reverb is blended in.");
    addKnob (size, "size", "SIZE", "Room size: from small plate to huge hall.");
    addKnob (decay, "decay", "DECAY", "Reverb tail length (RT60) in seconds.");
    addKnob (damping, "damping", "DAMPING", "Darkens the reverb tail over time. Higher = darker.");
    addKnob (lowcut, "lowcut", "LOW CUT", "Removes low frequencies before the reverb so it stays clean and clear.");
    addKnob (predelay, "predelay", "PRE-DELAY", "Delay before the reverb starts. Keeps the voice in front.");
    addKnob (width, "width", "WIDTH", "Stereo width of the reverb.");
    addKnob (output, "output", "OUTPUT", "Output level in dB.");
    link.setTooltip ("On: the Depth knob scales formant and reverb. Off: Depth does nothing and the knobs act on their own.");
    addAndMakeVisible (link); linkAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "link", link);

    addAndMakeVisible (presetBox); addAndMakeVisible (prev); addAndMakeVisible (next); addAndMakeVisible (save);
    refreshPresetMenu();
    presetBox.onChange = [this]
    {
        int id = presetBox.getSelectedId();
        if (id >= 1 && id < 1000) proc.applyFactory (id - 1);
        else if (id >= 1000) proc.loadUserPreset (presetBox.getText());
    };
    prev.onClick = [this] { stepPreset (-1); }; next.onClick = [this] { stepPreset (1); };
    save.onClick = [this]
    {
        auto* w = new juce::AlertWindow ("Save preset", "Preset name:", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("n", proc.currentPresetName); w->addButton ("Save", 1); w->addButton ("Cancel", 0);
        juce::Component::SafePointer<FormantSpaceEditor> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
        {
            if (r == 1 && safe != nullptr && safe->proc.saveUserPreset (w->getTextEditorContents ("n"))) safe->refreshPresetMenu();
            delete w;
        }));
    };
    help.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f)); help.setFont (juce::FontOptions (12.f));
    help.setJustificationType (juce::Justification::centred);
    help.setText ("Hover a control for help. Double-click a knob to reset.", juce::dontSendNotification);
    addAndMakeVisible (help);

    setResizable (true, true); setResizeLimits (560, 380, 1400, 950);
    getConstrainer()->setFixedAspectRatio (1.5);
    setSize (720, 480);
    startTimerHz (30);
}

void FormantSpaceEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = fs::getFactoryPresets();
    juce::String cat;
    auto* menu = presetBox.getRootMenu();
    juce::PopupMenu sub; juce::String subName;
    auto flush = [&] { if (sub.getNumItems() > 0) menu->addSubMenu (subName, sub); sub = juce::PopupMenu(); };
    for (size_t i = 0; i < all.size(); ++i)
    {
        if (subName != all[i].category) { flush(); subName = all[i].category; }
        sub.addItem ((int) i + 1, all[i].name);
    }
    flush();
    auto u = proc.listUserPresets();
    if (u.size() > 0) { juce::PopupMenu um; for (int i = 0; i < u.size(); ++i) um.addItem (1000 + i, u[i]); menu->addSubMenu ("User", um); }
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void FormantSpaceEditor::stepPreset (int d)
{
    int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void FormantSpaceEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    float s = getWidth() / 720.f;
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("FORMANT SPACE", juce::Rectangle<float> (20.f * s, 10.f * s, 260.f * s, 30.f * s), juce::Justification::left);
    // meters
    float o = proc.outLevel.load(), r = proc.reverbLevel.load();
    auto bar = [&] (juce::Rectangle<float> rc, float v, juce::Colour c)
    {
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (rc, 3.f);
        float h = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (v, -60.f) + 60.f) / 60.f) * rc.getHeight();
        g.setColour (c); g.fillRoundedRectangle (rc.withTop (rc.getBottom() - h), 3.f);
    };
    bar ({ getWidth() - 34.f * s, 60.f * s, 8.f * s, 280.f * s }, o, accent);
    bar ({ getWidth() - 20.f * s, 60.f * s, 8.f * s, 280.f * s }, r, accent2);
}

void FormantSpaceEditor::resized()
{
    float s = getWidth() / 720.f;
    auto top = getLocalBounds().removeFromTop ((int) (48 * s)).reduced ((int) (12 * s), (int) (8 * s));
    save.setBounds (top.removeFromRight ((int) (60 * s))); top.removeFromRight (4);
    next.setBounds (top.removeFromRight ((int) (30 * s))); prev.setBounds (top.removeFromRight ((int) (30 * s)));
    presetBox.setBounds (top.removeFromRight ((int) (220 * s)).reduced (4, 0));
    auto area = getLocalBounds().withTrimmedTop ((int) (56 * s)).withTrimmedBottom ((int) (28 * s)).withTrimmedRight ((int) (44 * s)).reduced ((int) (14 * s));
    auto row1 = area.removeFromTop ((int) (area.getHeight() * 0.55f));
    auto place = [&] (Knob& k, juce::Rectangle<int> r)
    {
        k.name.setBounds (r.removeFromTop ((int) (18 * s))); k.value.setBounds (r.removeFromBottom ((int) (18 * s))); k.s.setBounds (r);
        k.name.setFont (juce::FontOptions (12.f * s, juce::Font::bold)); k.value.setFont (juce::FontOptions (12.f * s));
    };
    int w = row1.getWidth();
    place (formant, row1.removeFromLeft (w / 4));
    place (depth, row1.removeFromLeft (w / 2));
    place (mix, row1);
    Knob* ks[] = { &size, &decay, &damping, &predelay, &lowcut, &width, &output };
    int cw = area.getWidth() / 8;
    for (auto* k : ks) place (*k, area.removeFromLeft (cw));
    link.setBounds (area.reduced (4, (int) (area.getHeight() * 0.3f)));
    help.setBounds (getLocalBounds().removeFromBottom ((int) (26 * s)));
    meterArea = juce::Rectangle<float> (getWidth() - 36.f * s, 58.f * s, 28.f * s, 284.f * s).getSmallestIntegerContainer();
}
