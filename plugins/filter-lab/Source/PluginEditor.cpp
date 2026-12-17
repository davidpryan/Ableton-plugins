#include "PluginEditor.h"

static const juce::Colour bg1 (0xff10131c), bg2 (0xff1d2236), accent (0xff7dd3fc), accent2 (0xfffb923c), panelCol (0x30000000);

FlLookAndFeel::FlLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff232a42));
    setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.15f));
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1b2033));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff232a42));
}

void FlLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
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
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff343c5c), cx, cy - ir, juce::Colour (0xff141828), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -ir, 3.6f, ir * 0.45f, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (al)); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (accent.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

// ---- step bars ----
int StepBars::indexAt (int x) const
{
    return juce::jlimit (0, filterlab::MaxSteps - 1, x * filterlab::MaxSteps / juce::jmax (1, getWidth()));
}
void StepBars::apply (juce::Point<int> pt)
{
    const int i = indexAt (pt.x);
    const float v = juce::jlimit (0.f, 1.f, 1.f - (float) (pt.y - 4) / juce::jmax (1.f, (float) getHeight() - 8.f));
    if (auto* prm = proc.apvts.getParameter (FilterLabProcessor::stepId (i)))
    {
        prm->beginChangeGesture(); prm->setValueNotifyingHost (v); prm->endChangeGesture();
    }
    lastIndex = i; repaint();
}
void StepBars::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (auto* prm = proc.apvts.getParameter (FilterLabProcessor::stepId (indexAt (e.x))))
    {
        prm->beginChangeGesture(); prm->setValueNotifyingHost (prm->getDefaultValue()); prm->endChangeGesture();
    }
    repaint();
}
void StepBars::paint (juce::Graphics& g)
{
    const int steps = juce::roundToInt (proc.apvts.getRawParameterValue ("seqSteps")->load());
    const int cur = proc.currentStep.load();
    const float w = (float) getWidth() / filterlab::MaxSteps, h = (float) getHeight();
    g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 6.f);
    for (int i = 0; i < filterlab::MaxSteps; ++i)
    {
        const float v = proc.apvts.getRawParameterValue (FilterLabProcessor::stepId (i))->load();
        const bool on = i < steps;
        auto col = i == cur && on ? accent2 : accent;
        auto cell = juce::Rectangle<float> (i * w + 3.f, 4.f, w - 6.f, h - 8.f);
        g.setColour (juce::Colours::white.withAlpha (on ? 0.06f : 0.025f)); g.fillRoundedRectangle (cell, 3.f);
        auto bar = cell.withTop (cell.getBottom() - cell.getHeight() * v);
        g.setColour (col.withAlpha (on ? 0.9f : 0.22f)); g.fillRoundedRectangle (bar, 3.f);
        if (i % 4 == 0) { g.setColour (juce::Colours::white.withAlpha (on ? 0.5f : 0.2f)); g.setFont (10.f); g.drawText (juce::String (i + 1), cell.toNearestInt().withHeight (12), juce::Justification::centredTop); }
    }
}

// ---- editor ----
void FilterLabEditor::addKnob (Knob& k, const juce::String& id, const juce::String& title, const juce::String& tip)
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

void FilterLabEditor::addCombo (Combo& c, const juce::String& id, const juce::String& tip)
{
    if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) c.box.addItemList (prm->choices, 1);
    c.box.setTooltip (tip);
    addAndMakeVisible (c.box);
    c.att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.box);
}

FilterLabEditor::FilterLabEditor (FilterLabProcessor& p) : AudioProcessorEditor (&p), proc (p), bars (p)
{
    setLookAndFeel (&laf);
    addKnob (cutoff, "cutoff", "CUTOFF", "Base cutoff frequency. The modulators move the filter around this point.");
    addKnob (res, "res", "RESONANCE", "Emphasis at the cutoff. Peak mode turns it into a bell boost.");
    addKnob (drive, "drive", "DRIVE", "Saturation ahead of the filter. Push it for a gritty, driven filter.");
    addKnob (envAmt, "envAmt", "AMOUNT", "How far the input level moves the cutoff, up to 6 octaves. Negative values close the filter on loud notes (ducking).");
    addKnob (envAtk, "envAttack", "ATTACK", "How fast the follower reacts to a louder input.");
    addKnob (envRel, "envRelease", "RELEASE", "How slowly the follower falls back after the input gets quieter.");
    addKnob (envSens, "envSens", "SENSITIVITY", "Gain into the follower. Raise it for quiet material, lower it for hot signals.");
    addKnob (lfoAmt, "lfoAmt", "AMOUNT", "LFO depth, up to plus and minus 6 octaves of cutoff.");
    addKnob (lfoRate, "lfoRate", "RATE", "LFO speed when Sync is Free.");
    addKnob (lfoStereo, "lfoStereo", "STEREO", "Offsets the right channel's LFO from the left, up to half a cycle.");
    addKnob (seqAmt, "seqAmt", "AMOUNT", "How far the step pattern moves the cutoff upward (negative moves it down).");
    addKnob (seqGlide, "seqGlide", "GLIDE", "Slides between steps. 0 is hard steps, 100% is a slow ramp.");
    addKnob (seqSteps, "seqSteps", "STEPS", "How many steps of the pattern play (2 to 16).");
    addKnob (voiceAmt, "voiceAmt", "VOICE", "Blend between the plain filtered sound and the voiced (radio, phone...) sound.");
    addKnob (mix, "mix", "MIX", "Dry/wet balance of the whole effect.");
    addKnob (output, "output", "OUTPUT", "Output level in dB.");
    addCombo (mode, "mode", "Low-pass, high-pass, band-pass, notch, or a resonant peak (bell) filter.");
    addCombo (slope, "slope", "12 or 24 dB per octave.");
    addCombo (lfoShape, "lfoShape", "LFO waveform. Sample & hold picks a new random cutoff each cycle.");
    addCombo (lfoSync, "lfoSync", "Free runs at the Rate knob. Tempo locks one cycle to the note length on the right.");
    addCombo (lfoDiv, "lfoDiv", "LFO cycle length when synced to the host tempo.");
    addCombo (seqDiv, "seqDiv", "Length of one sequencer step (locked to host tempo and position).");
    addCombo (voice, "voice", "Radio, telephone, walkie-talkie, megaphone and tiny-speaker band-limiting with presence and grit.");

    addAndMakeVisible (bars);
    addAndMakeVisible (randBtn); addAndMakeVisible (clearBtn);
    randBtn.setTooltip ("Fill the pattern with random values."); clearBtn.setTooltip ("Set every step to zero.");
    randBtn.onClick = [this]
    {
        juce::Random r;
        for (int i = 0; i < filterlab::MaxSteps; ++i)
            if (auto* q = proc.apvts.getParameter (FilterLabProcessor::stepId (i)))
            { q->beginChangeGesture(); q->setValueNotifyingHost (r.nextFloat() < 0.3f ? 0.f : r.nextFloat()); q->endChangeGesture(); }
        bars.repaint();
    };
    clearBtn.onClick = [this]
    {
        for (int i = 0; i < filterlab::MaxSteps; ++i)
            if (auto* q = proc.apvts.getParameter (FilterLabProcessor::stepId (i)))
            { q->beginChangeGesture(); q->setValueNotifyingHost (0.f); q->endChangeGesture(); }
        bars.repaint();
    };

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
    help.setText ("Hover a control for help. Double-click a knob to reset. The step pattern follows the host transport.", juce::dontSendNotification);
    addAndMakeVisible (help);

    setResizable (true, true); setResizeLimits (675, 465, 1800, 1240);
    getConstrainer()->setFixedAspectRatio (900.0 / 620.0);
    setSize (900, 620);
    startTimerHz (30);
}

void FilterLabEditor::timerCallback()
{
    const int sync = (int) proc.apvts.getRawParameterValue ("lfoSync")->load();
    if (sync != lastSync)
    {   // rate knob only applies when free, division only when synced
        lastSync = sync;
        lfoRate.s.setEnabled (sync == 0); lfoDiv.box.setEnabled (sync == 1);
    }
    repaint (displayArea.expanded (2));
    bars.repaint();
}

void FilterLabEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = filterlab::getFactoryPresets();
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

void FilterLabEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void FilterLabEditor::paintDisplay (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (r, 6.f);
    auto inner = r.reduced (8.f, 10.f);
    const float fMin = 20.f, fMax = 20000.f, dbMin = -42.f, dbMax = 24.f;
    auto xOf = [&] (float f) { return inner.getX() + std::log (f / fMin) / std::log (fMax / fMin) * inner.getWidth(); };
    auto yOf = [&] (float d) { return inner.getBottom() - juce::jlimit (0.f, 1.f, (d - dbMin) / (dbMax - dbMin)) * inner.getHeight(); };
    g.setFont (10.f);
    for (float f : { 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f })
    {
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawVerticalLine ((int) xOf (f), inner.getY(), inner.getBottom());
        if (juce::approximatelyEqual (f, 100.f) || juce::approximatelyEqual (f, 1000.f) || juce::approximatelyEqual (f, 10000.f))
        {
            g.setColour (juce::Colours::white.withAlpha (0.4f));
            g.drawText (f >= 1000.f ? juce::String (f / 1000.f, 0) + "k" : juce::String ((int) f), (int) xOf (f) + 2, (int) inner.getBottom() - 12, 30, 12, juce::Justification::left);
        }
    }
    for (float d : { -36.f, -24.f, -12.f, 0.f, 12.f })
    {
        g.setColour (juce::Colours::white.withAlpha (juce::approximatelyEqual (d, 0.f) ? 0.18f : 0.07f)); g.drawHorizontalLine ((int) yOf (d), inner.getX(), inner.getRight());
    }
    auto& a = proc.apvts;
    const int m = juce::roundToInt (a.getRawParameterValue ("mode")->load());
    const bool s24 = a.getRawParameterValue ("slope")->load() > 0.5f;
    const float rs = a.getRawParameterValue ("res")->load(), base = a.getRawParameterValue ("cutoff")->load();
    const float cut = juce::jlimit (20.f, 20000.f, proc.modCutoff.load());
    const double sr = proc.sampleRate.load();
    juce::Path curve;
    for (int i = 0; i <= 240; ++i)
    {
        const float f = fMin * std::pow (fMax / fMin, (float) i / 240.f);
        const float d = 20.f * std::log10 (juce::jmax (1e-5f, filterlab::magnitudeAt (m, s24, cut, rs, f, sr)));
        const float x = xOf (f), y = yOf (d);
        if (i == 0) curve.startNewSubPath (x, y); else curve.lineTo (x, y);
    }
    juce::Path fill (curve);
    fill.lineTo (inner.getRight(), inner.getBottom()); fill.lineTo (inner.getX(), inner.getBottom()); fill.closeSubPath();
    g.setGradientFill (juce::ColourGradient (accent.withAlpha (0.35f), 0, inner.getY(), accent2.withAlpha (0.05f), 0, inner.getBottom(), false));
    g.fillPath (fill);
    g.setColour (accent); g.strokePath (curve, juce::PathStrokeType (2.f));
    g.setColour (juce::Colours::white.withAlpha (0.35f));
    const float bx = xOf (juce::jlimit (20.f, 20000.f, base));
    for (float y = inner.getY(); y < inner.getBottom(); y += 6.f) g.drawVerticalLine ((int) bx, y, juce::jmin (y + 2.f, inner.getBottom()));
    g.setColour (accent2); g.fillEllipse (xOf (cut) - 4.f, yOf (20.f * std::log10 (juce::jmax (1e-5f, filterlab::magnitudeAt (m, s24, cut, rs, cut, sr)))) - 4.f, 8.f, 8.f);
    const float lvl = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (proc.outLevel.load(), -60.f) + 60.f) / 60.f);
    g.setColour (accent.withAlpha (0.8f));
    g.fillRoundedRectangle (r.getRight() - 8.f, r.getBottom() - 6.f - (r.getHeight() - 12.f) * lvl, 4.f, (r.getHeight() - 12.f) * lvl, 2.f);
    if (a.getRawParameterValue ("voice")->load() > 0.5f)
    {
        g.setColour (accent2.withAlpha (0.9f)); g.setFont (juce::FontOptions (11.f, juce::Font::bold));
        g.drawText ("VOICE: " + a.getParameter ("voice")->getCurrentValueAsText().toUpperCase(), r.toNearestInt().reduced (12, 8), juce::Justification::topLeft);
    }
}

void FilterLabEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    const float s = getWidth() / 900.f;
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("FILTER LAB", (int) (18 * s), (int) (10 * s), (int) (180 * s), (int) (30 * s), juce::Justification::left);
    paintDisplay (g, displayArea.toFloat());
    auto panel = [&] (juce::Rectangle<int> r, const char* title)
    {
        g.setColour (panelCol); g.fillRoundedRectangle (r.toFloat(), 8.f);
        g.setColour (accent.withAlpha (0.85f)); g.setFont (juce::FontOptions (11.f * s, juce::Font::bold));
        g.drawText (title, r.getX() + (int) (10 * s), r.getY() + (int) (4 * s), r.getWidth() - 20, (int) (16 * s), juce::Justification::left);
    };
    panel (filterPanel, "FILTER"); panel (envPanel, "ENVELOPE FOLLOWER"); panel (lfoPanel, "LFO");
    panel (voicePanel, "VOICE AND OUTPUT"); panel (seqPanel, "STEP SEQUENCER");
}

void FilterLabEditor::resized()
{
    const float s = getWidth() / 900.f;
    auto S = [s] (int v) { return (int) (v * s); };
    auto top = getLocalBounds().removeFromTop (S (48)).reduced (S (12), S (8));
    save.setBounds (top.removeFromRight (S (60))); top.removeFromRight (4);
    next.setBounds (top.removeFromRight (S (30))); prev.setBounds (top.removeFromRight (S (30)));
    presetBox.setBounds (top.removeFromRight (S (220)).reduced (4, 0));
    top.removeFromLeft (S (180));
    mode.box.setBounds (top.removeFromLeft (S (130)).reduced (4, 0));
    slope.box.setBounds (top.removeFromLeft (S (130)).reduced (4, 0));

    const int m = S (14), gap = S (8), W = getWidth() - 2 * m;
    auto place = [&] (Knob& k, juce::Rectangle<int> r)
    {
        k.name.setBounds (r.removeFromTop (S (16))); k.value.setBounds (r.removeFromBottom (S (16))); k.s.setBounds (r);
        k.name.setFont (juce::FontOptions (11.f * s, juce::Font::bold)); k.value.setFont (juce::FontOptions (11.f * s));
    };
    auto row = [&] (std::initializer_list<Knob*> ks, juce::Rectangle<int> r)
    {
        const int w = r.getWidth() / (int) ks.size();
        for (auto* k : ks) place (*k, r.removeFromLeft (w));
    };

    // row A: response display and the filter knobs
    const int yA = S (52), hA = S (180);
    displayArea = { m, yA, (int) (W * 0.6f), hA };
    filterPanel = { displayArea.getRight() + gap, yA, W - displayArea.getWidth() - gap, hA };
    row ({ &cutoff, &res, &drive }, filterPanel.withTrimmedTop (S (20)).reduced (S (6), 2));

    // row B: envelope, LFO, voice and output
    const int yB = yA + hA + gap, hB = S (170);
    envPanel = { m, yB, (int) (W * 0.33f), hB };
    lfoPanel = { envPanel.getRight() + gap, yB, (int) (W * 0.36f), hB };
    voicePanel = { lfoPanel.getRight() + gap, yB, W + m - lfoPanel.getRight() - gap, hB };
    row ({ &envAmt, &envAtk, &envRel, &envSens }, envPanel.withTrimmedTop (S (22)).reduced (S (6), 2));
    {
        auto r = lfoPanel.withTrimmedTop (S (20)).reduced (S (6), 2);
        auto combos = r.removeFromTop (S (26));
        const int cw = combos.getWidth() / 3;
        lfoShape.box.setBounds (combos.removeFromLeft (cw).reduced (2, 1));
        lfoSync.box.setBounds (combos.removeFromLeft (cw).reduced (2, 1));
        lfoDiv.box.setBounds (combos.reduced (2, 1));
        row ({ &lfoAmt, &lfoRate, &lfoStereo }, r);
    }
    {
        auto r = voicePanel.withTrimmedTop (S (20)).reduced (S (6), 2);
        voice.box.setBounds (r.removeFromTop (S (26)).reduced (2, 1));
        row ({ &voiceAmt, &mix, &output }, r);
    }

    // row C: sequencer
    const int yC = yB + hB + gap, hC = getHeight() - yC - S (30);
    seqPanel = { m, yC, W, hC };
    {
        auto r = seqPanel.withTrimmedTop (S (20)).reduced (S (6), 2);
        auto left = r.removeFromLeft ((int) (r.getWidth() * 0.42f));
        auto btns = left.removeFromTop (S (26));
        seqDiv.box.setBounds (btns.removeFromLeft (S (90)).reduced (2, 1));
        randBtn.setBounds (btns.removeFromLeft (S (74)).reduced (2, 1));
        clearBtn.setBounds (btns.removeFromLeft (S (60)).reduced (2, 1));
        row ({ &seqAmt, &seqGlide, &seqSteps }, left);
        bars.setBounds (r.reduced (S (4), S (2)));
    }
    help.setBounds (getLocalBounds().removeFromBottom (S (26)));
}
