#include "PluginEditor.h"

static const juce::Colour bg1 (0xff0f1a1c), bg2 (0xff1b3236), accent (0xff5eead4), accent2 (0xfff0abfc);

void MlLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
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
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff2c4a4f), cx, cy - ir, juce::Colour (0xff10201f), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -ir, 3.6f, ir * 0.45f, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (al)); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (accent.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

void ModLabEditor::addKnob (Knob& k, const juce::String& id, const juce::String& title, const juce::String& tip)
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

ModLabEditor::ModLabEditor (ModLabProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    addKnob (rate, "rate", "RATE", "Speed of the modulation LFO.");
    addKnob (depth, "depth", "DEPTH", "How far the LFO moves the delay time (chorus, ensemble, flanger, dimension) or the sweep range (phaser, disperser).");
    addKnob (mix, "mix", "MIX", "Dry/wet balance. Flangers and phasers sound classic around 50%. Disperser is usually at 100%.");
    addKnob (feedback, "feedback", "FEEDBACK", "Feeds the wet signal back in. Negative values give a hollow, through-zero style sound.");
    addKnob (delay, "delay", "DELAY", "Centre delay time. Short (1-5 ms) for flanging, 8-25 ms for chorus and ensemble. Used by the delay-based modes.");
    addKnob (freq, "freq", "FREQUENCY", "Centre frequency of the all-pass chain. Used by Phaser and Disperser.");
    addKnob (stereo, "stereo", "STEREO", "Phase offset between the left and right LFOs. 100% is fully opposed.");
    addKnob (stages, "stages", "STAGES", "Number of all-pass stages. More stages give more notches (phaser) or a longer smear (disperser).");
    addKnob (tone, "tone", "TONE", "Low-pass on the wet signal. Turn down for dark, tape-like movement.");
    addKnob (output, "output", "OUTPUT", "Output level in dB.");

    addAndMakeVisible (modeBox);
    modeBox.addItemList (juce::StringArray { "Chorus", "Ensemble", "Flanger", "Phaser", "Dimension", "Disperser" }, 1);
    modeBox.setTooltip ("Chorus, Ensemble (3 voices), Flanger, Phaser, Dimension (static widener) or Disperser (all-pass smear).");
    modeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "mode", modeBox);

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
    help.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f)); help.setFont (juce::FontOptions (12.f));
    help.setJustificationType (juce::Justification::centred);
    help.setText ("Hover a control for help. Double-click a knob to reset.", juce::dontSendNotification);
    addAndMakeVisible (help);

    setResizable (true, true); setResizeLimits (560, 380, 1400, 950);
    getConstrainer()->setFixedAspectRatio (1.5);
    setSize (720, 480);
    startTimerHz (30);
}

void ModLabEditor::timerCallback()
{
    const int m = (int) proc.apvts.getRawParameterValue ("mode")->load();
    if (m != lastMode)
    {   // grey out the knobs the current mode doesn't use
        lastMode = m;
        const bool allpass = m == modlab::Phaser || m == modlab::Disperser;
        delay.s.setEnabled (! allpass); freq.s.setEnabled (allpass); stages.s.setEnabled (allpass);
        feedback.s.setEnabled (m != modlab::Dimension);
        repaint();
    }
    repaint (scopeArea.expanded (40, 20));
}

void ModLabEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = modlab::getFactoryPresets();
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

void ModLabEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void ModLabEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    const float s = getWidth() / 720.f;
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("MOD LAB", (int) (20 * s), (int) (10 * s), (int) (160 * s), (int) (30 * s), juce::Justification::left);

    // LFO scope: one cycle of the LFO with a dot at the current phase (left and right)
    auto r = scopeArea.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (r, 6.f);
    const float depthV = proc.apvts.getRawParameterValue ("depth")->load();
    const float off = 0.5f * proc.apvts.getRawParameterValue ("stereo")->load();
    const float ph = proc.lfoPhase.load();
    auto yAt = [&] (float x) { return r.getCentreY() - std::sin (juce::MathConstants<float>::twoPi * x) * (0.15f + 0.8f * depthV) * r.getHeight() * 0.42f; };
    for (int c = 0; c < 2; ++c)
    {
        juce::Path path;
        for (int i = 0; i <= 120; ++i)
        {
            const float t = (float) i / 120.f, x = r.getX() + t * r.getWidth(), y = yAt (t + (c ? off : 0.f));
            if (i == 0) path.startNewSubPath (x, y); else path.lineTo (x, y);
        }
        g.setColour ((c ? accent2 : accent).withAlpha (0.55f)); g.strokePath (path, juce::PathStrokeType (1.6f));
        const float t = std::fmod (ph, 1.f);
        g.setColour (c ? accent2 : accent);
        g.fillEllipse (r.getX() + t * r.getWidth() - 4.f, yAt (t + (c ? off : 0.f)) - 4.f, 8.f, 8.f);
    }
    const float o = proc.outLevel.load();
    juce::Rectangle<float> rc ((float) getWidth() - 24.f * s, 60.f * s, 8.f * s, 280.f * s);
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (rc, 3.f);
    const float h = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (o, -60.f) + 60.f) / 60.f) * rc.getHeight();
    g.setColour (accent); g.fillRoundedRectangle (rc.withTop (rc.getBottom() - h), 3.f);
}

void ModLabEditor::resized()
{
    const float s = getWidth() / 720.f;
    auto top = getLocalBounds().removeFromTop ((int) (48 * s)).reduced ((int) (12 * s), (int) (8 * s));
    save.setBounds (top.removeFromRight ((int) (60 * s))); top.removeFromRight (4);
    next.setBounds (top.removeFromRight ((int) (30 * s))); prev.setBounds (top.removeFromRight ((int) (30 * s)));
    presetBox.setBounds (top.removeFromRight ((int) (210 * s)).reduced (4, 0));
    top.removeFromLeft ((int) (150 * s));
    modeBox.setBounds (top.removeFromLeft ((int) (150 * s)).reduced (4, 0));

    auto area = getLocalBounds().withTrimmedTop ((int) (56 * s)).withTrimmedBottom ((int) (28 * s)).withTrimmedRight ((int) (36 * s)).reduced ((int) (14 * s));
    scopeArea = area.removeFromTop ((int) (area.getHeight() * 0.22f)).reduced (0, (int) (4 * s));
    auto row1 = area.removeFromTop (area.getHeight() / 2), row2 = area;
    auto place = [&] (Knob& k, juce::Rectangle<int> r)
    {
        k.name.setBounds (r.removeFromTop ((int) (18 * s))); k.value.setBounds (r.removeFromBottom ((int) (18 * s))); k.s.setBounds (r);
        k.name.setFont (juce::FontOptions (12.f * s, juce::Font::bold)); k.value.setFont (juce::FontOptions (12.f * s));
    };
    Knob* a[] = { &rate, &depth, &mix, &feedback, &stereo };
    Knob* b[] = { &delay, &freq, &stages, &tone, &output };
    const int cw = row1.getWidth() / 5;
    for (auto* k : a) place (*k, row1.removeFromLeft (cw));
    for (auto* k : b) place (*k, row2.removeFromLeft (cw));
    help.setBounds (getLocalBounds().removeFromBottom ((int) (26 * s)));
}
