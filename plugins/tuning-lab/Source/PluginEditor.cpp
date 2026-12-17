#include "PluginEditor.h"

static const juce::Colour bg1 (0xff12101f), bg2 (0xff2a2145), accent (0xfffbbf24), accent2 (0xfff472b6);

void TlLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const float ang = a0 + pos * (a1 - a0), th = juce::jmax (3.f, r * 0.12f);
    const float al = s.isEnabled() ? 1.f : 0.35f;
    juce::Path track; track.addCentredArc (cx, cy, r - th, r - th, 0, a0, a1, true);
    g.setColour (juce::Colours::white.withAlpha (0.1f * al)); g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float zero = s.getMinimum() < 0 ? (float) s.valueToProportionOfLength (0.0) : 0.f;
    juce::Path val; val.addCentredArc (cx, cy, r - th, r - th, 0, a0 + zero * (a1 - a0), ang, true);
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (al), cx - r, cy, accent2.withAlpha (al), cx + r, cy, false));
    g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float ir = r - th * 2.2f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b2f63), cx, cy - ir, juce::Colour (0xff17122b), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -ir, 3.6f, ir * 0.45f, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (al)); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (accent.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

void TuningLabEditor::addKnob (Knob& k, const juce::String& id, const juce::String& title, const juce::String& tip)
{
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.s.setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
    k.s.setTooltip (tip);
    auto* prm = proc.apvts.getParameter (id);
    k.s.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    k.s.onValueChange = [&k, prm] { k.value.setText (prm->getCurrentValueAsText(), juce::dontSendNotification); };
    k.name.setText (title, juce::dontSendNotification); k.name.setJustificationType (juce::Justification::centred);
    k.name.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f));
    k.value.setJustificationType (juce::Justification::centred); k.value.setColour (juce::Label::textColourId, accent);
    addAndMakeVisible (k.s); addAndMakeVisible (k.name); addAndMakeVisible (k.value);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    k.value.setText (prm->getCurrentValueAsText(), juce::dontSendNotification);
}

void TuningLabEditor::addCombo (juce::ComboBox& c, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& att, const juce::String& id, const juce::String& tip)
{
    auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id));
    c.addItemList (prm->choices, 1); c.setTooltip (tip);
    addAndMakeVisible (c);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c);
}

TuningLabEditor::TuningLabEditor (TuningLabProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    addKnob (ref, "ref", "A4 REFERENCE", "Concert pitch of the whole tuning. 440 Hz is standard; 432 and 415 (baroque) are common alternatives.");
    addKnob (fine, "fine", "FINE TUNE", "Shifts every note by up to 100 cents.");
    addKnob (level, "level", "PREVIEW LEVEL", "Level of the built-in preview synth.");
    addCombo (scaleBox, scaleAtt, "scale", "The tuning system. Pick a maqam, raga, equal division or historical temperament, or load your own .scl file.");
    addCombo (tonicBox, tonicAtt, "tonic", "The note the scale starts on. Maqam presets suggest D, the usual home key for Rast and Bayati.");
    addCombo (mappingBox, mappingAtt, "mapping", "Snap: keys on a normal 12-key layout play the nearest scale degree (best for maqam and raga). Linear: every key is the next scale degree (best for 19, 24, 31, 53 and other large scales). Auto picks for you.");
    addCombo (bendBox, bendAtt, "bend", "Pitch bend range that your synth uses for each note. MPE synths default to 48 semitones. Set the synth to the same value.");
    addAndMakeVisible (previewBtn); addAndMakeVisible (mpeBtn);
    previewBtn.setTooltip ("Plays a built-in tone at the exact tuned pitch, so you can hear the scale without another instrument.");
    mpeBtn.setTooltip ("Sends the retuned notes out as MPE: one note per MIDI channel (2-16) with its own pitch bend. Route the MIDI to an MPE-capable synth.");
    previewAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "preview", previewBtn);
    mpeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "mpe", mpeBtn);
    addAndMakeVisible (loadScl);
    loadScl.setTooltip ("Import any scale in the Scala (.scl) format. Thousands are available at the Scale Archive.");
    loadScl.onClick = [this] { chooseScalaFile(); };

    addAndMakeVisible (presetBox); addAndMakeVisible (prev); addAndMakeVisible (next); addAndMakeVisible (save);
    refreshPresetMenu();
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id >= 1 && id < 1000) proc.applyFactory (id - 1);
        else if (id >= 1000) proc.loadUserPreset (presetBox.getText());
    };
    prev.onClick = [this] { stepPreset (-1); }; next.onClick = [this] { stepPreset (1); };
    save.onClick = [this]
    {
        auto* w = new juce::AlertWindow ("Save preset", "Preset name:", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("n", proc.currentPresetName); w->addButton ("Save", 1); w->addButton ("Cancel", 0);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1 && proc.saveUserPreset (w->getTextEditorContents ("n"))) refreshPresetMenu();
            delete w;
        }));
    };
    status.setColour (juce::Label::textColourId, accent); status.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (status);
    help.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f)); help.setFont (juce::FontOptions (12.f));
    help.setJustificationType (juce::Justification::centred);
    help.setText ("Hover a control for help. Double-click a knob to reset.", juce::dontSendNotification);
    addAndMakeVisible (help);

    setResizable (true, true); setResizeLimits (600, 380, 1500, 950);
    getConstrainer()->setFixedAspectRatio (1.6);
    setSize (800, 500);
    startTimerHz (30);
}

void TuningLabEditor::chooseScalaFile()
{
    chooser = std::make_shared<juce::FileChooser> ("Choose a Scala scale", juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.scl");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (! f.existsAsFile()) return;
        auto err = proc.loadScalaText (f.loadFileAsString());
        if (err.isEmpty()) { proc.currentPresetName = f.getFileNameWithoutExtension(); presetBox.setText (proc.currentPresetName, juce::dontSendNotification); }
        else juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "Tuning Lab", err);
    });
}

void TuningLabEditor::timerCallback()
{
    auto sc = proc.getActiveScale();
    const int key = proc.lastKey.load(), held = proc.heldCount.load();
    juce::String t = juce::String (sc->name) + "   " + juce::String (sc->size()) + " notes per " + juce::String (sc->period, 1) + " cents";
    if (key >= 0 && held > 0)
    {
        const double target = proc.lastTarget.load(), dev = (target - key) * 100.0;
        t << "   |   " << juce::MidiMessage::getMidiNoteName (key, true, true, 4) << " plays " << juce::String (440.0 * std::pow (2.0, (target - 69.0) / 12.0), 2)
          << " Hz (" << (dev >= 0 ? "+" : "") << juce::String (dev, 1) << " cents)";
    }
    status.setText (t, juce::dontSendNotification);
    repaint (rulerArea.expanded (10, 30));
}

void TuningLabEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = tuninglab::getScalePresets();
    auto* menu = presetBox.getRootMenu();
    juce::PopupMenu sub; juce::String subName;
    auto flush = [&] { if (sub.getNumItems() > 0) menu->addSubMenu (subName, sub); sub = juce::PopupMenu(); };
    for (size_t i = 0; i < all.size(); ++i)
    {
        if (subName != juce::String (all[i].category)) { flush(); subName = juce::String (all[i].category); }
        sub.addItem ((int) i + 1, juce::String (all[i].name));
    }
    flush();
    auto u = proc.listUserPresets();
    if (u.size() > 0) { juce::PopupMenu um; for (int i = 0; i < u.size(); ++i) um.addItem (1000 + i, u[i]); menu->addSubMenu ("User", um); }
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void TuningLabEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void TuningLabEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    const float s = getWidth() / 800.f;
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("TUNING LAB", (int) (20 * s), (int) (10 * s), (int) (180 * s), (int) (30 * s), juce::Justification::left);

    // Pitch ruler: one period. Faint lines are 12-TET semitones, bright lines are this scale's degrees.
    auto r = rulerArea.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (r, 6.f);
    auto sc = proc.getActiveScale();
    const double period = sc->period;
    auto inner = r.reduced (14.f * s, 10.f * s);
    auto xAt = [&] (double cents) { return inner.getX() + (float) (cents / period) * inner.getWidth(); };
    g.setFont (juce::FontOptions (10.f * s));
    for (int c = 0; c * 100.0 <= period + 0.01; ++c)
    {
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.drawLine (xAt (c * 100.0), inner.getY() + inner.getHeight() * 0.55f, xAt (c * 100.0), inner.getBottom() - 14.f * s, 1.f);
    }
    const int active = proc.heldCount.load() > 0 ? proc.lastDegree.load() : -1;
    for (int i = 0; i < sc->size(); ++i)
    {
        const double c = sc->degrees[(size_t) i];
        const bool on = i == active;
        g.setColour ((on ? accent2 : accent).withAlpha (on ? 1.f : 0.85f));
        const float x = xAt (c), top = inner.getY() + (on ? 0.f : 6.f * s);
        g.drawLine (x, top, x, inner.getBottom() - 14.f * s, on ? 3.f : 2.f);
        g.fillEllipse (x - 3.5f * s, top - 3.f * s, 7.f * s, 7.f * s);
        if (sc->size() <= 26)
        {
            g.setColour (juce::Colours::white.withAlpha (0.75f));
            g.drawText (juce::String (juce::roundToInt (c)), (int) x - 20, (int) (inner.getBottom() - 13.f * s), 40, (int) (12.f * s), juce::Justification::centred);
        }
    }
    g.setColour (juce::Colours::white.withAlpha (0.45f));
    g.drawText ("0", (int) inner.getX() - 10, (int) (inner.getBottom() - 13.f * s), 20, (int) (12.f * s), juce::Justification::centred);
    g.drawText (juce::String (juce::roundToInt (period)) + " cents", (int) inner.getRight() - 50, (int) inner.getY(), 60, (int) (12.f * s), juce::Justification::right);
}

void TuningLabEditor::resized()
{
    const float s = getWidth() / 800.f;
    auto top = getLocalBounds().removeFromTop ((int) (48 * s)).reduced ((int) (12 * s), (int) (8 * s));
    save.setBounds (top.removeFromRight ((int) (60 * s))); top.removeFromRight (4);
    next.setBounds (top.removeFromRight ((int) (30 * s))); prev.setBounds (top.removeFromRight ((int) (30 * s)));
    presetBox.setBounds (top.removeFromRight ((int) (240 * s)).reduced (4, 0));

    auto area = getLocalBounds().withTrimmedTop ((int) (56 * s)).withTrimmedBottom ((int) (28 * s)).reduced ((int) (16 * s));
    status.setBounds (area.removeFromTop ((int) (22 * s)));
    status.setFont (juce::FontOptions (13.f * s));
    rulerArea = area.removeFromTop ((int) (area.getHeight() * 0.32f)).reduced (0, (int) (4 * s));

    auto row1 = area.removeFromTop ((int) (44 * s)).reduced (0, (int) (6 * s));
    const int cw = row1.getWidth() / 4;
    scaleBox.setBounds (row1.removeFromLeft (cw).reduced ((int) (4 * s), 0));
    tonicBox.setBounds (row1.removeFromLeft (cw).reduced ((int) (4 * s), 0));
    mappingBox.setBounds (row1.removeFromLeft (cw).reduced ((int) (4 * s), 0));
    bendBox.setBounds (row1.reduced ((int) (4 * s), 0));

    auto row2 = area;
    auto place = [&] (Knob& k, juce::Rectangle<int> r)
    {
        k.name.setBounds (r.removeFromTop ((int) (18 * s))); k.value.setBounds (r.removeFromBottom ((int) (18 * s))); k.s.setBounds (r);
        k.name.setFont (juce::FontOptions (12.f * s, juce::Font::bold)); k.value.setFont (juce::FontOptions (12.f * s));
    };
    place (ref, row2.removeFromLeft (cw)); place (fine, row2.removeFromLeft (cw)); place (level, row2.removeFromLeft (cw));
    auto col = row2.reduced ((int) (8 * s), (int) (6 * s));
    const int bh = col.getHeight() / 3;
    previewBtn.setBounds (col.removeFromTop (bh)); mpeBtn.setBounds (col.removeFromTop (bh)); loadScl.setBounds (col.reduced (0, (int) (4 * s)));
    help.setBounds (getLocalBounds().removeFromBottom ((int) (26 * s)));
}
