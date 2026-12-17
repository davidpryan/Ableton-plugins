#include "PluginEditor.h"

static const juce::Colour bg1 (0xff120d1c), bg2 (0xff2a1646), accent (0xfff97316), accent2 (0xffa78bfa);

void LelLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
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
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff3b2a5c), cx, cy - ir, juce::Colour (0xff170f26), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -ir, 3.6f, ir * 0.45f, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (al)); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (accent.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

void LowEndLabEditor::addKnob (Knob& k, const juce::String& id, const juce::String& title, const juce::String& tip)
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

LowEndLabEditor::LowEndLabEditor (LowEndLabProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    addKnob (monoFreq, "monoFreq", "MONO BELOW", "Everything below this frequency is summed to mono. 100-150 Hz is typical for club and streaming; up to 250 Hz is vinyl-safe.");
    addKnob (monoAmt, "monoAmt", "MONO AMOUNT", "0% leaves the low end untouched, 100% is fully mono below the crossover.");
    addKnob (harmMix, "harmMix", "HARMONICS", "Level of the generated harmonics added on top of the original. Helps bass and 808s stay audible on small speakers.");
    addKnob (harmDrive, "harmDrive", "DRIVE", "How hard the low band is saturated to make harmonics.");
    addKnob (harmFreq, "harmFreq", "SOURCE", "Frequency of the bass fundamental the harmonics are built from. Set it near the lowest note or kick body.");
    addKnob (harmTone, "harmTone", "TONE", "Low-pass on the generated harmonics. Turn down for a rounder, darker result.");
    addKnob (rumbleMix, "rumbleMix", "RUMBLE", "Level of the techno rumble: the low end of your kick sent through a long dense reverb, then filtered.");
    addKnob (rumbleDecay, "rumbleDecay", "DECAY", "Length of the rumble tail. Short for rolling grooves, long for dark tunnels.");
    addKnob (rumbleFreq, "rumbleFreq", "FILTER", "Low-pass on the rumble. Lower is darker and subbier, higher is more audible on club systems.");
    addKnob (rumbleDuck, "rumbleDuck", "DUCK", "How much the incoming kick pushes the rumble down, so the tail swells back between kicks.");
    addKnob (output, "output", "OUTPUT", "Output level in dB.");

    addAndMakeVisible (typeBox);
    typeBox.addItemList (juce::StringArray { "Even", "Odd", "Both" }, 1);
    typeBox.setTooltip ("Even harmonics sound warm and tube-like (octave up). Odd harmonics are edgier and more tape or fuzz like. Both blends the two.");
    typeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "harmType", typeBox);
    typeLabel.setText ("HARMONIC TYPE", juce::dontSendNotification); typeLabel.setJustificationType (juce::Justification::centred);
    typeLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f)); addAndMakeVisible (typeLabel);

    addAndMakeVisible (keyBox);
    keyBox.addItemList (juce::StringArray { "Off", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
    keyBox.setTooltip ("Root note of your track. The tuning check tells you how far the kick's pitch is from this note.");
    keyAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "key", keyBox);
    keyLabel.setText ("TRACK KEY", juce::dontSendNotification); keyLabel.setJustificationType (juce::Justification::centred);
    keyLabel.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f)); addAndMakeVisible (keyLabel);

    addAndMakeVisible (capture); addAndMakeVisible (clearRef);
    capture.setTooltip ("Play the kick alone, then press to store its pitch. Switch to the bass and the panel compares the two.");
    capture.onClick = [this] { if (shownHz > 0.f) kickHz = shownHz; };
    clearRef.onClick = [this] { kickHz = 0.f; };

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

    setResizable (true, true); setResizeLimits (560, 420, 1400, 1050);
    getConstrainer()->setFixedAspectRatio (720.0 / 540.0);
    setSize (720, 540);
    startTimerHz (30);
}

void LowEndLabEditor::updateTuning()
{
    float lvl = -90.f;
    const float hz = proc.detectPitch (&lvl);
    levelDb = lvl; detHz = hz;
    if (hz > 0.f) { shownHz = hz; holdFrames = 0; }
    else if (++holdFrames > 14) shownHz = 0.f;   // keep the last reading briefly after the note ends
}

static juce::String centsText (float cents) { return (cents >= 0 ? "+" : "") + juce::String (juce::roundToInt (cents)) + " cents"; }

juce::String LowEndLabEditor::verdict() const
{
    if (shownHz <= 0.f) return "Play a kick or bass note to check its pitch.";
    const float midi = lowend::hzToMidi (shownHz);
    const int key = juce::roundToInt (proc.apvts.getRawParameterValue ("key")->load());
    if (kickHz > 0.f && std::abs (shownHz - kickHz) > 0.5f)
    {
        // compare to the captured kick: interval folded to +-6 semitones around the nearest octave
        const float semis = midi - lowend::hzToMidi (kickHz);
        float folded = std::fmod (semis, 12.f); if (folded > 6.f) folded -= 12.f; if (folded < -6.f) folded += 12.f;
        const int nearest = juce::roundToInt (folded);
        const float cents = (folded - (float) nearest) * 100.f;
        static const char* names[] = { "same note", "minor 2nd", "major 2nd", "minor 3rd", "major 3rd", "perfect 4th", "tritone" };
        if (nearest == 0)
            return std::abs (cents) <= 12.f ? "Bass and kick are in tune (" + centsText (cents) + ")."
                                           : "Bass is " + centsText (cents) + " from the kick. Retune the kick by " + centsText (-cents) + ".";
        return juce::String ("Bass is a ") + names[juce::jmin (6, std::abs (nearest))] + (nearest < 0 ? " below" : " above")
             + " the kick" + (std::abs (nearest) == 1 || std::abs (nearest) == 2 || std::abs (nearest) == 6 ? ": likely to clash." : ".");
    }
    if (key > 0)
    {
        const float rel = midi - (float) (key - 1 + 0);   // pitch class relative to the root (C = 0)
        float folded = std::fmod (rel, 12.f); if (folded > 6.f) folded -= 12.f; if (folded < -6.f) folded += 12.f;
        const int nearest = juce::roundToInt (folded);
        const float cents = (folded - (float) nearest) * 100.f;
        if (nearest == 0) return std::abs (cents) <= 12.f ? "Kick is tuned to the key (" + centsText (cents) + ")." : "Kick is " + centsText (cents) + " from the root. Retune it by " + centsText (-cents) + ".";
        const int semis = (nearest + 12) % 12; static const int good[] = { 0, 3, 4, 5, 7, 8, 10 };
        bool inKey = false; for (int g : good) inKey = inKey || semis == g;
        return juce::String ("Pitch is ") + juce::String (std::abs (nearest)) + (nearest > 0 ? " semitones above" : " semitones below") + " the root" + (inKey ? "." : ". Not a common chord tone: check the tuning.");
    }
    return "Set the track key, or capture the kick to compare the bass.";
}

void LowEndLabEditor::timerCallback()
{
    if (++tick % 4 == 0) updateTuning();
    repaint (tunePanel.expanded (4));
    repaint (meterArea.expanded (6));
}

void LowEndLabEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = lowend::getFactoryPresets();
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

void LowEndLabEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void LowEndLabEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    const float s = getWidth() / 720.f;
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("LOW END LAB", (int) (20 * s), (int) (10 * s), (int) (200 * s), (int) (30 * s), juce::Justification::left);

    // section captions
    g.setFont (juce::FontOptions (11.f * s, juce::Font::bold)); g.setColour (accent2.withAlpha (0.9f));
    const int cw = (int) ((getWidth() - 50 * s) / 6.f);
    const int x0 = (int) (14 * s);
    g.drawText ("MONO", x0, (int) (54 * s), cw * 2, (int) (14 * s), juce::Justification::centred);
    g.drawText ("HARMONICS", x0 + cw * 2, (int) (54 * s), cw * 4, (int) (14 * s), juce::Justification::centred);
    g.drawText ("TECHNO RUMBLE", x0, (int) (200 * s), cw * 4, (int) (14 * s), juce::Justification::centred);

    // tuning panel
    auto r = tunePanel.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.28f)); g.fillRoundedRectangle (r, 8.f);
    g.setColour (accent2.withAlpha (0.9f)); g.setFont (juce::FontOptions (11.f * s, juce::Font::bold));
    g.drawText ("KICK / BASS TUNING CHECK", (int) r.getX() + 10, (int) r.getY() + 4, (int) (220 * s), (int) (14 * s), juce::Justification::left);

    juce::String noteTxt = "--", hzTxt = "";
    float cents = 0.f;
    if (shownHz > 0.f)
    {
        const float midi = lowend::hzToMidi (shownHz); const int m = juce::roundToInt (midi);
        cents = (midi - (float) m) * 100.f;
        noteTxt = juce::String (lowend::noteName (m)) + juce::String (m / 12 - 1);
        hzTxt = juce::String (shownHz, 1) + " Hz  " + centsText (cents);
    }
    g.setColour (shownHz > 0.f ? juce::Colours::white : juce::Colours::white.withAlpha (0.35f));
    g.setFont (juce::FontOptions (40.f * s, juce::Font::bold));
    g.drawText (noteTxt, (int) r.getX() + 12, (int) r.getY() + (int) (20 * s), (int) (110 * s), (int) (50 * s), juce::Justification::left);
    g.setFont (juce::FontOptions (13.f * s)); g.setColour (accent);
    g.drawText (hzTxt, (int) r.getX() + (int) (118 * s), (int) r.getY() + (int) (22 * s), (int) (170 * s), (int) (18 * s), juce::Justification::left);
    if (kickHz > 0.f)
    {
        const float km = lowend::hzToMidi (kickHz); const int ki = juce::roundToInt (km);
        g.setColour (juce::Colours::white.withAlpha (0.7f));
        g.drawText ("Kick: " + juce::String (lowend::noteName (ki)) + juce::String (ki / 12 - 1) + "  " + juce::String (kickHz, 1) + " Hz",
                    (int) r.getX() + (int) (118 * s), (int) r.getY() + (int) (42 * s), (int) (170 * s), (int) (18 * s), juce::Justification::left);
    }
    // cents bar
    juce::Rectangle<float> bar (r.getX() + 12, r.getY() + 74 * s, 270 * s, 8 * s);
    g.setColour (juce::Colours::white.withAlpha (0.1f)); g.fillRoundedRectangle (bar, 4.f);
    g.setColour (juce::Colours::white.withAlpha (0.35f)); g.fillRect (bar.getCentreX() - 1, bar.getY() - 3, 2.f, bar.getHeight() + 6);
    if (shownHz > 0.f)
    {
        const float t = juce::jlimit (-50.f, 50.f, cents) / 50.f;
        g.setColour (std::abs (cents) < 12.f ? juce::Colour (0xff4ade80) : accent);
        g.fillEllipse (bar.getCentreX() + t * bar.getWidth() * 0.5f - 6.f, bar.getCentreY() - 6.f, 12.f, 12.f);
    }
    g.setColour (juce::Colours::white.withAlpha (0.85f)); g.setFont (juce::FontOptions (13.f * s));
    g.drawFittedText (verdict(), (int) (r.getX() + 300 * s), (int) r.getY() + (int) (20 * s), (int) (r.getWidth() - 310 * s), (int) (62 * s), juce::Justification::topLeft, 3);

    // output meter and low-band correlation
    const float o = proc.outLevel.load();
    juce::Rectangle<float> rc ((float) getWidth() - 24.f * s, 58.f * s, 8.f * s, 280.f * s);
    meterArea = rc.toNearestInt();
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (rc, 3.f);
    const float h = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (o, -60.f) + 60.f) / 60.f) * rc.getHeight();
    g.setColour (accent); g.fillRoundedRectangle (rc.withTop (rc.getBottom() - h), 3.f);
    g.setColour (juce::Colours::white.withAlpha (0.6f)); g.setFont (juce::FontOptions (10.f * s));
    g.drawText ("LOW L/R " + juce::String (proc.lowCorr.load(), 2), (int) (getWidth() - 140 * s), (int) (200 * s), (int) (116 * s), (int) (14 * s), juce::Justification::right);
}

void LowEndLabEditor::resized()
{
    const float s = getWidth() / 720.f;
    auto top = getLocalBounds().removeFromTop ((int) (48 * s)).reduced ((int) (12 * s), (int) (8 * s));
    save.setBounds (top.removeFromRight ((int) (60 * s))); top.removeFromRight (4);
    next.setBounds (top.removeFromRight ((int) (30 * s))); prev.setBounds (top.removeFromRight ((int) (30 * s)));
    presetBox.setBounds (top.removeFromRight ((int) (230 * s)).reduced (4, 0));

    const int cw = (int) ((getWidth() - 50 * s) / 6.f);
    const int rowH = (int) (118 * s);
    auto place = [&] (Knob& k, juce::Rectangle<int> r)
    {
        k.name.setBounds (r.removeFromTop ((int) (18 * s))); k.value.setBounds (r.removeFromBottom ((int) (18 * s))); k.s.setBounds (r);
        k.name.setFont (juce::FontOptions (12.f * s, juce::Font::bold)); k.value.setFont (juce::FontOptions (12.f * s));
    };
    const int y1 = (int) (70 * s), y2 = (int) (216 * s), x0 = (int) (14 * s);
    Knob* a[] = { &monoFreq, &monoAmt, &harmMix, &harmDrive, &harmFreq, &harmTone };
    Knob* b[] = { &rumbleMix, &rumbleDecay, &rumbleFreq, &rumbleDuck };
    for (int i = 0; i < 6; ++i) place (*a[i], { x0 + i * cw, y1, cw, rowH });
    for (int i = 0; i < 4; ++i) place (*b[i], { x0 + i * cw, y2, cw, rowH });
    place (output, { x0 + 4 * cw, y2, cw, rowH });
    typeLabel.setBounds (x0 + 5 * cw, y2, cw, (int) (18 * s));
    typeBox.setBounds (juce::Rectangle<int> (x0 + 5 * cw, y2 + (int) (22 * s), cw, (int) (26 * s)).reduced ((int) (6 * s), 0));
    keyLabel.setBounds (x0 + 5 * cw, y2 + (int) (62 * s), cw, (int) (18 * s));
    keyBox.setBounds (juce::Rectangle<int> (x0 + 5 * cw, y2 + (int) (84 * s), cw, (int) (26 * s)).reduced ((int) (6 * s), 0));
    typeLabel.setFont (juce::FontOptions (12.f * s, juce::Font::bold)); keyLabel.setFont (juce::FontOptions (12.f * s, juce::Font::bold));

    tunePanel = { x0, (int) (344 * s), (int) (getWidth() - 50 * s) , (int) (150 * s) };
    // buttons live in the lower part of the tuning panel
    capture.setBounds (tunePanel.getX() + (int) (12 * s), tunePanel.getBottom() - (int) (44 * s), (int) (120 * s), (int) (28 * s));
    clearRef.setBounds (capture.getRight() + 6, capture.getY(), (int) (60 * s), (int) (28 * s));
    help.setBounds (getLocalBounds().removeFromBottom ((int) (26 * s)));
}
