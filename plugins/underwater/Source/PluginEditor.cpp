#include "PluginEditor.h"

static const juce::Colour bgTop (0xff0a2a43), bgBot (0xff03111f), aqua (0xff4de3d6), foam (0xff9be8ff), deep (0xff2b6cb0);

void UwLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.f);
    float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    float ang = a0 + pos * (a1 - a0), th = juce::jmax (3.f, r * 0.12f);
    juce::Path track; track.addCentredArc (cx, cy, r - th, r - th, 0, a0, a1, true);
    g.setColour (juce::Colours::white.withAlpha (0.1f)); g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path val; val.addCentredArc (cx, cy, r - th, r - th, 0, a0, ang, true);
    g.setGradientFill (juce::ColourGradient (deep, cx - r, cy, aqua, cx + r, cy, false));
    g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    float ir = r - th * 2.2f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff184a6b), cx, cy - ir, juce::Colour (0xff071a2b), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -ir, 3.6f, ir * 0.45f, 1.5f);
    g.setColour (foam); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (aqua.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

void UnderwaterEditor::addKnob (Knob& k, const juce::String& id, const juce::String& title, const juce::String& tip)
{
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.s.setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
    k.s.setTooltip (tip);
    auto* par = proc.apvts.getParameter (id);
    k.s.setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));
    // getCurrentValueAsText() leaves out the unit label (Hz, dB): append it.
    auto text = [par] { auto txt = par->getCurrentValueAsText(); return par->getLabel().isNotEmpty() ? txt + " " + par->getLabel() : txt; };
    k.s.onValueChange = [&k, text] { k.value.setText (text(), juce::dontSendNotification); };
    k.name.setText (title, juce::dontSendNotification); k.name.setJustificationType (juce::Justification::centred);
    k.name.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f));
    k.value.setJustificationType (juce::Justification::centred); k.value.setColour (juce::Label::textColourId, aqua);
    addAndMakeVisible (k.s); addAndMakeVisible (k.name); addAndMakeVisible (k.value);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    k.value.setText (text(), juce::dontSendNotification);
}

UnderwaterEditor::UnderwaterEditor (UnderwaterProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    addKnob (depth, "depth", "DEPTH", "One-knob macro: sinks the sound deeper. Lowers the cutoff, increases the motion and narrows the stereo image.");
    addKnob (current, "current", "CURRENT", "Speed of the water movement. Slow = long drifting tides, fast = choppy waves.");
    addKnob (turbulence, "turbulence", "TURBULENCE", "Randomness of the filter drift. 0 = regular sine sweep, 100% = unpredictable random walk.");
    addKnob (wobble, "wobble", "WOBBLE", "Amount of gentle pitch wobble, like sound bending through water.");
    addKnob (resonance, "resonance", "RESONANCE", "Emphasis at the cutoff. Higher values give a hollow, bubbly, whale-like sweep.");
    addKnob (tone, "tone", "TONE", "Base brightness before Depth and the current push it down. Lower = more muffled.");
    addKnob (width, "width", "WIDTH", "Stereo width of the wet signal. Depth narrows it further.");
    addKnob (mix, "mix", "MIX", "Dry/wet blend. Dry signal is time-aligned so mixing never combs.");
    addKnob (smear, "smear", "SMEAR", "Chorus-like blur: blends in a second, oppositely modulated delay tap.");
    addKnob (output, "output", "OUTPUT", "Output level in dB.");

    addKnob (speed, "speed", "SPEED", "Varispeed for the Slowed and Fog modes. 0.80x is a classic slowed edit; lower drops pitch further (shown in semitones).");
    addKnob (space, "space", "SPACE", "Reverb amount for the Slowed and Fog modes.");
    addKnob (decay, "decay", "DECAY", "Reverb length, 1 to 20 seconds (Fog stretches it further).");
    addKnob (grit, "grit", "GRIT", "Soft saturation into the reverb. Higher = dirtier, murkier tails.");
    modeBox.addItemList ({ "Classic", "Slowed + Reverb", "Witch-House Fog" }, 1);
    modeBox.setTooltip ("Classic = the original drifting underwater filter. Slowed + Reverb adds varispeed and a big reverb. Witch-House Fog goes darker, longer and grittier.");
    modeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "mode", modeBox);
    addAndMakeVisible (modeBox);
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
        juce::Component::SafePointer<UnderwaterEditor> safe (this);
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
        {
            if (r == 1 && safe != nullptr && safe->proc.saveUserPreset (w->getTextEditorContents ("n"))) safe->refreshPresetMenu();
            delete w;
        }));
    };
    help.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.55f)); help.setFont (juce::FontOptions (12.f));
    help.setJustificationType (juce::Justification::centred);
    help.setText ("Hover a control for help. Double-click a knob to reset. Pick a Mode, then try Speed and Space.", juce::dontSendNotification);
    addAndMakeVisible (help);

    setResizable (true, true); setResizeLimits (560, 460, 1400, 1170);
    getConstrainer()->setFixedAspectRatio (1.2);
    setSize (720, 600);
    startTimerHz (30);
}

void UnderwaterEditor::timerCallback()
{
    t += 1.f / 30.f;
    repaint (display); // only the animated display changes
    if (proc.currentPresetName != shownPresetName && ! presetBox.isPopupActive())
    {   // keep the preset box in sync when the host restores state or changes program
        shownPresetName = proc.currentPresetName;
        presetBox.setText (shownPresetName, juce::dontSendNotification);
    }
}

void UnderwaterEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = uwp::getFactoryPresets();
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

void UnderwaterEditor::stepPreset (int d)
{
    int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void UnderwaterEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bgTop, 0, 0, bgBot, 0, (float) getHeight(), false)); g.fillAll();
    float s = getWidth() / 720.f;
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("UNDERWATER", (int) (20 * s), (int) (10 * s), (int) (200 * s), (int) (30 * s), juce::Justification::left);

    // live display: filter response + drifting cutoff + waves
    auto d = display.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (d, 8.f);
    juce::Graphics::ScopedSaveState ss (g); g.reduceClipRegion (display);
    float lvl = proc.outLevel.load(); smoothLevel += (juce::jlimit (0.f, 1.f, lvl) - smoothLevel) * 0.2f;
    smoothFc += (proc.cutoffHz.load() - smoothFc) * 0.3f;
    const float q = 0.6f + proc.resNow.load() * proc.resNow.load() * 9.f;
    for (int layer = 0; layer < 3; ++layer)
    {
        juce::Path w; const float amp = d.getHeight() * (0.05f + 0.05f * smoothLevel) * (1.f + layer * 0.5f);
        w.startNewSubPath (d.getX(), d.getBottom());
        for (float x = 0; x <= d.getWidth(); x += 4.f)
            w.lineTo (d.getX() + x, d.getBottom() - d.getHeight() * (0.15f + 0.08f * layer) + amp * std::sin (x * 0.02f * (1 + layer) + t * (0.8f + 0.4f * layer) + proc.wobbleNow.load() * 2.f));
        w.lineTo (d.getRight(), d.getBottom()); w.closeSubPath();
        g.setColour (deep.withAlpha (0.18f + 0.06f * layer)); g.fillPath (w);
    }
    juce::Path resp; bool first = true;
    for (float x = 0; x <= d.getWidth(); x += 3.f)
    {
        const float f = 20.f * std::pow (1000.f, x / d.getWidth());          // 20 Hz .. 20 kHz
        const float r = f / smoothFc, den = std::sqrt ((1.f - r * r) * (1.f - r * r) + r * r / (q * q));
        const float mag = 1.f / juce::jmax (0.01f, den) / (1.f + r * r * 0.5f);
        const float db = juce::jlimit (-60.f, 18.f, 20.f * std::log10 (mag));
        const float yy = d.getY() + d.getHeight() * (1.f - (db + 60.f) / 78.f * 0.9f) - 4.f;
        if (first) { resp.startNewSubPath (d.getX() + x, yy); first = false; } else resp.lineTo (d.getX() + x, yy);
    }
    g.setColour (aqua); g.strokePath (resp, juce::PathStrokeType (2.f));
    g.setColour (foam.withAlpha (0.5f)); g.setFont (juce::FontOptions (11.f * s));
    g.drawText (smoothFc >= 1000.f ? juce::String (smoothFc / 1000.f, 2) + " kHz" : juce::String (smoothFc, 0) + " Hz", display.reduced (8).removeFromTop (16), juce::Justification::topRight);
    // bubbles
    for (int i = 0; i < 7; ++i)
    {
        float ph = std::fmod (t * (0.12f + 0.03f * i) + i * 0.37f, 1.f);
        g.setColour (foam.withAlpha (0.25f * (1.f - ph)));
        g.drawEllipse (d.getX() + d.getWidth() * (0.1f + 0.13f * i) + 6.f * std::sin (t + i), d.getBottom() - ph * d.getHeight(), 5.f * s, 5.f * s, 1.f);
    }
}

void UnderwaterEditor::resized()
{
    float s = getWidth() / 720.f;
    auto top = getLocalBounds().removeFromTop ((int) (48 * s)).reduced ((int) (12 * s), (int) (8 * s));
    save.setBounds (top.removeFromRight ((int) (60 * s))); top.removeFromRight (4);
    next.setBounds (top.removeFromRight ((int) (30 * s))); prev.setBounds (top.removeFromRight ((int) (30 * s)));
    presetBox.setBounds (top.removeFromRight ((int) (220 * s)).reduced (4, 0));
    modeBox.setBounds (top.removeFromRight ((int) (170 * s)).reduced (4, 0));
    auto area = getLocalBounds().withTrimmedTop ((int) (52 * s)).withTrimmedBottom ((int) (28 * s)).reduced ((int) (14 * s));
    display = area.removeFromTop ((int) (area.getHeight() * 0.26f)).reduced (0, 2);
    area.removeFromTop ((int) (6 * s));
    auto place = [&] (Knob& k, juce::Rectangle<int> r)
    {
        k.name.setBounds (r.removeFromTop ((int) (18 * s))); k.value.setBounds (r.removeFromBottom ((int) (18 * s))); k.s.setBounds (r);
        k.name.setFont (juce::FontOptions (12.f * s, juce::Font::bold)); k.value.setFont (juce::FontOptions (12.f * s));
    };
    auto row1 = area.removeFromTop (area.getHeight() / 3);
    auto row2 = area.removeFromTop (area.getHeight() / 2);
    Knob* r1[] = { &depth, &current, &turbulence, &wobble, &resonance };
    Knob* r2[] = { &tone, &width, &smear, &mix, &output };
    int cw = row1.getWidth() / 5;
    for (auto* k : r1) place (*k, row1.removeFromLeft (cw));
    for (auto* k : r2) place (*k, row2.removeFromLeft (cw));
    Knob* r3[] = { &speed, &space, &decay, &grit };
    area.removeFromLeft (cw / 2);
    for (auto* k : r3) place (*k, area.removeFromLeft (cw));
    help.setBounds (getLocalBounds().removeFromBottom ((int) (26 * s)));
}
