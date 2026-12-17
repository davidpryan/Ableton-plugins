#include "PluginEditor.h"

static const juce::Colour bg1 (0xff140c0c), bg2 (0xff3a1a14), accent (0xffffb347), accent2 (0xffff5e62);

void RiLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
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
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a2c28), cx, cy - ir, juce::Colour (0xff201010), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -ir, 3.6f, ir * 0.45f, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (al)); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (accent.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

void RiserImpactEditor::addKnob (Knob& k, const juce::String& id, const juce::String& title, const juce::String& tip)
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

RiserImpactEditor::RiserImpactEditor (RiserImpactProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    addKnob (length, "length", "LENGTH", "Length in seconds when Sync is off. Riser, downlifter and braam length; impact decay.");
    addKnob (tension, "tension", "TENSION", "How far the pitch of the tonal layer climbs (riser) or falls (downlifter). Also sets the depth of an impact's pitch drop.");
    addKnob (curve, "curve", "CURVE", "1 is a straight ramp. Higher values hold back and then explode at the end of the build.");
    addKnob (tone, "tone", "TONE", "Level of the pitched layer: detuned saws for risers and braams, a body thump for impacts.");
    addKnob (noise, "noise", "NOISE", "Level of the noise layer: the classic sweep for risers, the crash and rumble for impacts.");
    addKnob (cutLo, "cutlo", "FILTER LOW", "Where the low-pass filter starts (risers) or ends (downlifters, impacts, braams).");
    addKnob (cutHi, "cuthi", "FILTER HIGH", "Where the low-pass filter ends (risers) or starts (downlifters, impacts, braams).");
    addKnob (reso, "reso", "RESONANCE", "Filter resonance. High values whistle as the filter sweeps.");
    addKnob (width, "width", "WIDTH", "Stereo spread of the noise and saw layers.");
    addKnob (drive, "drive", "DRIVE", "Saturation before the filter. Adds grit and fattens braams.");
    addKnob (detune, "detune", "DETUNE", "Spread between the saws of the pitched layer.");
    addKnob (sub, "sub", "SUB", "Level of the sub-bass layer in impacts and braams.");
    addKnob (decay, "decay", "IMPACT DECAY", "Length of the impact tail in Build-up mode.");
    addKnob (input, "input", "INPUT SWEEP", "FX use: how much the host audio input is high-pass swept along with the riser. Enable the plug-in's audio input in your host.");
    addKnob (revMix, "revmix", "REVERB", "Reverb amount. Impacts and braams get their size from this.");
    addKnob (revSize, "revsize", "SIZE", "Reverb room size.");
    addKnob (output, "output", "OUTPUT", "Output level in dB.");

    addAndMakeVisible (modeBox);
    modeBox.addItemList (juce::StringArray { "Riser", "Downlifter", "Impact", "Braam", "Build-up" }, 1);
    modeBox.setTooltip ("Riser, Downlifter, Impact (boom), Braam (brass stab) or Build-up (riser into an impact). Play a MIDI note to fire it; the note sets the pitch.");
    modeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "mode", modeBox);
    addAndMakeVisible (barsBox);
    barsBox.addItemList (juce::StringArray { "1 beat", "2 beats", "1 bar", "2 bars", "4 bars", "8 bars" }, 1);
    barsBox.setTooltip ("Length when tempo sync is on.");
    barsAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "bars", barsBox);
    addAndMakeVisible (syncBtn);
    syncBtn.setTooltip ("Lock the length to the host tempo.");
    syncAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "sync", syncBtn);

    addAndMakeVisible (presetBox); addAndMakeVisible (prev); addAndMakeVisible (next); addAndMakeVisible (save); addAndMakeVisible (fireBtn);
    fireBtn.setTooltip ("Trigger the sound without MIDI (middle C).");
    fireBtn.onClick = [this] { proc.fire(); };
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
    help.setText ("Play a MIDI note (or press FIRE) to trigger. Hover a control for help. Double-click a knob to reset.", juce::dontSendNotification);
    addAndMakeVisible (help);

    setResizable (true, true); setResizeLimits (640, 420, 1500, 1000);
    getConstrainer()->setFixedAspectRatio (1.6);
    setSize (800, 500);
    startTimerHz (30);
}

void RiserImpactEditor::timerCallback()
{
    const int m = (int) proc.apvts.getRawParameterValue ("mode")->load();
    const bool sync = proc.apvts.getRawParameterValue ("sync")->load() > 0.5f;
    if (m != lastMode)
    {   // grey out the knobs the current mode doesn't use
        lastMode = m;
        const bool rise = m == ri::Riser || m == ri::Downlifter || m == ri::Build;
        curve.s.setEnabled (rise); detune.s.setEnabled (m != ri::Impact || true);
        sub.s.setEnabled (m == ri::Impact || m == ri::Braam || m == ri::Build);
        decay.s.setEnabled (m == ri::Build);
        repaint();
    }
    length.s.setEnabled (! sync); barsBox.setEnabled (sync);
    repaint (scopeArea.expanded (40, 20));
}

void RiserImpactEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = ri::getFactoryPresets();
    auto* menu = presetBox.getRootMenu();
    juce::PopupMenu subMenu; juce::String subName;
    auto flush = [&] { if (subMenu.getNumItems() > 0) menu->addSubMenu (subName, subMenu); subMenu = juce::PopupMenu(); };
    for (size_t i = 0; i < all.size(); ++i)
    {
        if (subName != all[i].category) { flush(); subName = all[i].category; }
        subMenu.addItem ((int) i + 1, all[i].name);
    }
    flush();
    auto u = proc.listUserPresets();
    if (u.size() > 0) { juce::PopupMenu um; for (int i = 0; i < u.size(); ++i) um.addItem (1000 + i, u[i]); menu->addSubMenu ("User", um); }
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void RiserImpactEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void RiserImpactEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    const float s = getWidth() / 800.f;
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("RISER AND IMPACT", (int) (20 * s), (int) (10 * s), (int) (230 * s), (int) (30 * s), juce::Justification::left);

    // Shape view: the sweep curve for the current mode, with a playhead while a voice is running
    auto r = scopeArea.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.28f)); g.fillRoundedRectangle (r, 6.f);
    const int m = (int) proc.apvts.getRawParameterValue ("mode")->load();
    const float curveV = proc.apvts.getRawParameterValue ("curve")->load();
    auto shape = [&] (float x) -> float
    {
        switch (m)
        {
            case ri::Riser: return std::pow (x, curveV);
            case ri::Downlifter: return std::pow (1.f - x, curveV);
            case ri::Impact: return std::exp (-x * 5.f);
            case ri::Braam: return (1.f - std::exp (-x * 40.f)) * std::exp (-x * 3.5f);
            default: return x < 0.7f ? 0.8f * std::pow (x / 0.7f, curveV) : std::exp (-(x - 0.7f) * 10.f);
        }
    };
    auto inner = r.reduced (8.f, 8.f);
    juce::Path path, fill;
    for (int i = 0; i <= 160; ++i)
    {
        const float t = (float) i / 160.f, x = inner.getX() + t * inner.getWidth(), y = inner.getBottom() - shape (t) * inner.getHeight();
        if (i == 0) { path.startNewSubPath (x, y); fill.startNewSubPath (x, inner.getBottom()); fill.lineTo (x, y); }
        else { path.lineTo (x, y); fill.lineTo (x, y); }
    }
    fill.lineTo (inner.getRight(), inner.getBottom()); fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (accent2.withAlpha (0.35f), 0, inner.getY(), accent.withAlpha (0.05f), 0, inner.getBottom(), false));
    g.fillPath (fill);
    g.setColour (accent); g.strokePath (path, juce::PathStrokeType (2.f));
    const float pr = proc.progress.load();
    if (pr > 0.f)
    {
        const float x = inner.getX() + pr * inner.getWidth();
        g.setColour (juce::Colours::white.withAlpha (0.85f)); g.drawLine (x, inner.getY(), x, inner.getBottom(), 1.5f);
        g.fillEllipse (x - 4.f, inner.getBottom() - shape (pr) * inner.getHeight() - 4.f, 8.f, 8.f);
    }
    const float o = proc.outLevel.load();
    juce::Rectangle<float> rc ((float) getWidth() - 24.f * s, 60.f * s, 8.f * s, 280.f * s);
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (rc, 3.f);
    const float h = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (o, -60.f) + 60.f) / 60.f) * rc.getHeight();
    g.setColour (accent); g.fillRoundedRectangle (rc.withTop (rc.getBottom() - h), 3.f);
}

void RiserImpactEditor::resized()
{
    const float s = getWidth() / 800.f;
    auto top = getLocalBounds().removeFromTop ((int) (48 * s)).reduced ((int) (12 * s), (int) (8 * s));
    save.setBounds (top.removeFromRight ((int) (60 * s))); top.removeFromRight (4);
    next.setBounds (top.removeFromRight ((int) (30 * s))); prev.setBounds (top.removeFromRight ((int) (30 * s)));
    presetBox.setBounds (top.removeFromRight ((int) (200 * s)).reduced (4, 0));
    fireBtn.setBounds (top.removeFromRight ((int) (70 * s)).reduced (4, 0));
    top.removeFromLeft ((int) (230 * s));
    modeBox.setBounds (top.removeFromLeft ((int) (120 * s)).reduced (4, 0));
    syncBtn.setBounds (top.removeFromLeft ((int) (70 * s)));
    barsBox.setBounds (top.removeFromLeft ((int) (100 * s)).reduced (4, 0));

    auto area = getLocalBounds().withTrimmedTop ((int) (56 * s)).withTrimmedBottom ((int) (28 * s)).withTrimmedRight ((int) (36 * s)).reduced ((int) (14 * s));
    scopeArea = area.removeFromTop ((int) (area.getHeight() * 0.26f)).reduced (0, (int) (4 * s));
    auto row1 = area.removeFromTop (area.getHeight() / 2), row2 = area;
    auto place = [&] (Knob& k, juce::Rectangle<int> r)
    {
        k.name.setBounds (r.removeFromTop ((int) (18 * s))); k.value.setBounds (r.removeFromBottom ((int) (18 * s))); k.s.setBounds (r);
        k.name.setFont (juce::FontOptions (12.f * s, juce::Font::bold)); k.value.setFont (juce::FontOptions (12.f * s));
    };
    Knob* a[] = { &length, &tension, &curve, &tone, &noise, &cutLo, &cutHi, &reso, &width };
    Knob* b[] = { &drive, &detune, &sub, &decay, &input, &revMix, &revSize, &output };
    const int cw = row1.getWidth() / 9;
    for (auto* k : a) place (*k, row1.removeFromLeft (cw));
    const int cw2 = row2.getWidth() / 8;
    for (auto* k : b) place (*k, row2.removeFromLeft (cw2));
    help.setBounds (getLocalBounds().removeFromBottom ((int) (26 * s)));
}
