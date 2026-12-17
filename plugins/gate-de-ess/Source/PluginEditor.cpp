#include "PluginEditor.h"

static const juce::Colour bg1 (0xff10171c), bg2 (0xff1c2a33), cDn (0xff7dd3fc), cGt (0xff5eead4), cDb (0xfffcd34d), cDs (0xfff0abfc);

void GdLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const float ang = a0 + pos * (a1 - a0), th = juce::jmax (3.f, r * 0.12f);
    const float al = s.isEnabled() ? 1.f : 0.35f;
    const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
    juce::Path track; track.addCentredArc (cx, cy, r - th, r - th, 0, a0, a1, true);
    g.setColour (juce::Colours::white.withAlpha (0.1f * al)); g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    juce::Path val; val.addCentredArc (cx, cy, r - th, r - th, 0, a0, ang, true);
    g.setColour (accent.withAlpha (al)); g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float ir = r - th * 2.2f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff33474f), cx, cy - ir, juce::Colour (0xff10191d), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -ir, 3.6f, ir * 0.45f, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (al)); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (accent.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

void GdLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hl, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    const auto c = b.findColour (juce::ToggleButton::tickColourId);
    const bool on = b.getToggleState();
    g.setColour (on ? c.withAlpha (hl ? 0.95f : 0.8f) : juce::Colours::white.withAlpha (hl ? 0.14f : 0.08f));
    g.fillRoundedRectangle (r, 5.f);
    g.setColour (on ? juce::Colour (0xff0b1114) : juce::Colours::white.withAlpha (0.75f));
    g.setFont (juce::FontOptions (juce::jmin (13.f, r.getHeight() * 0.62f), juce::Font::bold));
    g.drawText (b.getButtonText(), r.toNearestInt(), juce::Justification::centred);
}

void GateDeEssEditor::addKnob (Knob& k, const juce::String& id, const juce::String& title, const juce::String& tip)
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
    k.value.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (k.s); addAndMakeVisible (k.name); addAndMakeVisible (k.value);
    k.att = std::make_unique<SA> (proc.apvts, id, k.s);
    k.value.setText (prm->getCurrentValueAsText(), juce::dontSendNotification);
}

void GateDeEssEditor::addToggle (juce::ToggleButton& b, std::unique_ptr<BA>& a, const juce::String& id, const juce::String& text, const juce::String& tip)
{
    b.setButtonText (text); b.setTooltip (tip); b.setClickingTogglesState (true);
    addAndMakeVisible (b);
    a = std::make_unique<BA> (proc.apvts, id, b);
}

void GateDeEssEditor::addCombo (juce::ComboBox& c, std::unique_ptr<CA>& a, const juce::String& id, const juce::StringArray& items, const juce::String& tip)
{
    c.addItemList (items, 1); c.setTooltip (tip);
    addAndMakeVisible (c);
    a = std::make_unique<CA> (proc.apvts, id, c);
}

GateDeEssEditor::GateDeEssEditor (GateDeEssProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    // denoise
    addKnob (dnAmount, "dn_amount", "AMOUNT", "Maximum noise reduction in dB. Higher values remove more noise but can sound watery.");
    addKnob (dnSens, "dn_sens", "SENSITIVITY", "How far above the noise estimate a sound must rise to be kept. Higher removes more noise, and more of the quiet detail with it.");
    addKnob (dnSmooth, "dn_smooth", "SMOOTHING", "Smooths the gain changes over time and frequency. Raise it if you hear bubbling or musical noise.");
    addToggle (dnOn, dnOnA, "dn_on", "ON", "Switch the spectral denoiser on or off.");
    addToggle (dnLearn, dnLearnA, "dn_learn", "LEARN", "Hold while only the noise is playing (a second or two of room tone or hiss), then release. Choose Learned as the source to use that noise print.");
    addCombo (dnSource, dnSourceA, "dn_source", { "Adaptive", "Learned" }, "Adaptive follows the noise floor automatically. Learned uses the noise print you captured with Learn.");
    // gate
    addKnob (gtThresh, "gt_thresh", "THRESHOLD", "The gate opens above this level.");
    addKnob (gtRatio, "gt_ratio", "RATIO", "Expander mode only: how steeply the level is pushed down below the threshold.");
    addKnob (gtRange, "gt_range", "RANGE", "How far the gate closes. Small values are gentle; 80 dB is a full mute.");
    addKnob (gtAttack, "gt_attack", "ATTACK", "How quickly the gate opens.");
    addKnob (gtHold, "gt_hold", "HOLD", "How long the gate stays open after the level drops below the threshold.");
    addKnob (gtRelease, "gt_release", "RELEASE", "How quickly the gate closes after the hold time.");
    addKnob (gtHyst, "gt_hyst", "HYSTERESIS", "Gate mode: the level must fall this far below the threshold before the gate may close. Stops chatter on decaying tails.");
    addKnob (gtHp, "gt_hp", "KEY HP", "High-pass on the detector only. Raise it to stop low rumble or kick bleed opening the gate.");
    addKnob (gtLp, "gt_lp", "KEY LP", "Low-pass on the detector only. Lower it to ignore hiss and cymbal bleed.");
    addToggle (gtOn, gtOnA, "gt_on", "ON", "Switch the gate / expander on or off.");
    addToggle (gtListen, gtListenA, "gt_listen", "LISTEN", "Hear the detector (key) signal instead of the output.");
    addCombo (gtMode, gtModeA, "gt_mode", { "Gate", "Expander" }, "Gate closes fully to the Range. Expander turns the level down gradually below the threshold by the Ratio.");
    // de-breath
    addKnob (dbAmount, "db_amount", "REDUCTION", "How much the detected breaths are turned down.");
    addKnob (dbThresh, "db_thresh", "LEVEL", "Only sounds quieter than this are treated as breaths. Raise it if breaths are loud, lower it if words are being dipped.");
    addToggle (dbOn, dbOnA, "db_on", "ON", "Switch the de-breather on or off.");
    // de-ess
    addKnob (dsFreq, "ds_freq", "FREQUENCY", "Centre of the sibilance band. Around 5-6 kHz for male voices, 7-8 kHz for female.");
    addKnob (dsWidth, "ds_width", "WIDTH (Q)", "Higher is a narrower band. Lower catches a broader hiss.");
    addKnob (dsThresh, "ds_thresh", "THRESHOLD", "Sibilance above this level is turned down.");
    addKnob (dsRange, "ds_range", "RANGE", "Maximum reduction in dB.");
    addToggle (dsOn, dsOnA, "ds_on", "ON", "Switch the de-esser on or off.");
    addToggle (dsListen, dsListenA, "ds_listen", "LISTEN", "Hear the detector band, to find the right frequency.");
    addCombo (dsMode, dsModeA, "ds_mode", { "Split-band", "Wideband" }, "Split-band turns down only the sibilance band. Wideband turns the whole signal down, which is more transparent on a loud ess.");
    addKnob (output, "output", "OUTPUT", "Output level in dB.");

    const std::pair<Knob*, juce::Colour> colours[] = {
        { &dnAmount, cDn }, { &dnSens, cDn }, { &dnSmooth, cDn },
        { &gtThresh, cGt }, { &gtRatio, cGt }, { &gtRange, cGt }, { &gtAttack, cGt }, { &gtHold, cGt }, { &gtRelease, cGt }, { &gtHyst, cGt }, { &gtHp, cGt }, { &gtLp, cGt },
        { &dbAmount, cDb }, { &dbThresh, cDb }, { &dsFreq, cDs }, { &dsWidth, cDs }, { &dsThresh, cDs }, { &dsRange, cDs }, { &output, juce::Colours::white } };
    for (auto& [k, c] : colours) { k->s.setColour (juce::Slider::rotarySliderFillColourId, c); k->value.setColour (juce::Label::textColourId, c); }
    dnOn.setColour (juce::ToggleButton::tickColourId, cDn); dnLearn.setColour (juce::ToggleButton::tickColourId, cDn);
    gtOn.setColour (juce::ToggleButton::tickColourId, cGt); gtListen.setColour (juce::ToggleButton::tickColourId, cGt);
    dbOn.setColour (juce::ToggleButton::tickColourId, cDb);
    dsOn.setColour (juce::ToggleButton::tickColourId, cDs); dsListen.setColour (juce::ToggleButton::tickColourId, cDs);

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
    help.setText ("Hover a control for help. Double-click a knob to reset. Signal flow: Denoise > Gate > De-breath > De-ess.", juce::dontSendNotification);
    addAndMakeVisible (help);

    setResizable (true, true); setResizeLimits (640, 400, 1600, 1000);
    getConstrainer()->setFixedAspectRatio (1.6);
    setSize (960, 600);
    startTimerHz (30);
}

void GateDeEssEditor::timerCallback()
{
    auto dim = [] (bool on, std::initializer_list<juce::Component*> cs) { for (auto* c : cs) c->setAlpha (on ? 1.f : 0.45f); };
    const bool expander = gtMode.getSelectedItemIndex() == 1;
    dim (dnOn.getToggleState(), { &dnAmount.s, &dnSens.s, &dnSmooth.s });
    dim (gtOn.getToggleState(), { &gtThresh.s, &gtRatio.s, &gtRange.s, &gtAttack.s, &gtHold.s, &gtRelease.s, &gtHyst.s, &gtHp.s, &gtLp.s });
    dim (dbOn.getToggleState(), { &dbAmount.s, &dbThresh.s });
    dim (dsOn.getToggleState(), { &dsFreq.s, &dsWidth.s, &dsThresh.s, &dsRange.s });
    gtRatio.s.setEnabled (expander); gtHyst.s.setEnabled (! expander);
    repaint();
}

void GateDeEssEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = gd::getFactoryPresets();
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

void GateDeEssEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void GateDeEssEditor::paintPanel (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& title, bool on, juce::Colour c)
{
    g.setColour (juce::Colours::black.withAlpha (0.25f)); g.fillRoundedRectangle (r, 8.f);
    g.setColour (c.withAlpha (on ? 0.55f : 0.15f)); g.drawRoundedRectangle (r, 8.f, 1.2f);
    g.setColour (juce::Colours::white.withAlpha (on ? 0.95f : 0.5f));
    g.setFont (juce::FontOptions (15.f * (float) getWidth() / 960.f, juce::Font::bold));
    g.drawText (title, r.withTrimmedLeft (58.f * (float) getWidth() / 960.f).withHeight (30.f * (float) getWidth() / 960.f), juce::Justification::centredLeft);
}

void GateDeEssEditor::paintGrMeter (juce::Graphics& g, juce::Rectangle<float> r, float gr, float range, juce::Colour c)
{
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (r, 3.f);
    const float w = juce::jlimit (0.f, 1.f, -gr / range) * r.getWidth();
    g.setColour (c); g.fillRoundedRectangle (r.withLeft (r.getRight() - w), 3.f);
    g.setColour (juce::Colours::white.withAlpha (0.55f)); g.setFont (juce::FontOptions (r.getHeight() * 1.25f));
    g.drawText ("GR " + juce::String (gr, 1) + " dB", r.translated (0, -r.getHeight() * 1.4f).withHeight (r.getHeight() * 1.3f), juce::Justification::centredLeft);
}

void GateDeEssEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    const float s = getWidth() / 960.f;
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("GATE AND DE-ESS", (int) (20 * s), (int) (10 * s), (int) (260 * s), (int) (30 * s), juce::Justification::left);

    paintPanel (g, pDn, "DENOISE", dnOn.getToggleState(), cDn);
    paintPanel (g, pGt, gtMode.getSelectedItemIndex() == 1 ? "EXPANDER" : "GATE", gtOn.getToggleState(), cGt);
    paintPanel (g, pDb, "DE-BREATH", dbOn.getToggleState(), cDb);
    paintPanel (g, pDs, "DE-ESS", dsOn.getToggleState(), cDs);
    paintPanel (g, pOut, "OUTPUT", true, juce::Colours::white);

    // denoise spectrum: live spectrum (filled) and the noise estimate (line)
    auto sp = spectrumArea;
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (sp, 5.f);
    auto yOf = [&] (float db) { return sp.getBottom() - juce::jlimit (0.f, 1.f, (db + 120.f) / 100.f) * sp.getHeight(); };   // -120 .. -20 dB
    const auto& dn = proc.denoiser();
    juce::Path fill, line;
    for (int b = 0; b < gd::DISP; ++b)
    {
        const float x = sp.getX() + sp.getWidth() * (float) b / (gd::DISP - 1);
        const float ys = yOf (dn.dispSpec[b].load()), yn = yOf (dn.dispNoise[b].load());
        if (b == 0) { fill.startNewSubPath (x, sp.getBottom()); fill.lineTo (x, ys); line.startNewSubPath (x, yn); }
        else { fill.lineTo (x, ys); line.lineTo (x, yn); }
        if (b == gd::DISP - 1) { fill.lineTo (x, sp.getBottom()); fill.closeSubPath(); }
    }
    g.setColour (cDn.withAlpha (0.28f)); g.fillPath (fill);
    g.setColour (cDb); g.strokePath (line, juce::PathStrokeType (1.6f));
    g.setColour (juce::Colours::white.withAlpha (0.5f)); g.setFont (juce::FontOptions (11.f * s));
    g.drawText (dnLearn.getToggleState() ? "Learning noise..." : (dnSource.getSelectedItemIndex() == 1 ? (proc.hasNoiseProfile() ? "Noise print (yellow)" : "No noise print yet: press Learn") : "Noise estimate (yellow)"),
                sp.reduced (6.f, 3.f).toNearestInt(), juce::Justification::topRight);

    const float gh = 8.f * s;
    paintGrMeter (g, { pDn.getX() + 14 * s, pDn.getBottom() - 14 * s - gh, pDn.getWidth() - 28 * s, gh }, proc.grDenoise.load(), 24.f, cDn);
    paintGrMeter (g, { pGt.getX() + 14 * s, pGt.getBottom() - 14 * s - gh, pGt.getWidth() - 28 * s, gh }, proc.grGate.load(), 60.f, cGt);
    paintGrMeter (g, { pDb.getX() + 14 * s, pDb.getBottom() - 14 * s - gh, pDb.getWidth() - 28 * s, gh }, proc.grBreath.load(), 18.f, cDb);
    paintGrMeter (g, { pDs.getX() + 14 * s, pDs.getBottom() - 14 * s - gh, pDs.getWidth() - 28 * s, gh }, proc.grDeess.load(), 24.f, cDs);

    // in/out meters in the output panel
    auto meter = [&] (juce::Rectangle<float> r, float lvl, const juce::String& label)
    {
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (r, 3.f);
        const float h = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (lvl, -60.f) + 60.f) / 60.f) * r.getHeight();
        g.setColour (juce::Colours::white.withAlpha (0.85f)); g.fillRoundedRectangle (r.withTop (r.getBottom() - h), 3.f);
        g.setColour (juce::Colours::white.withAlpha (0.6f)); g.setFont (juce::FontOptions (11.f * s));
        g.drawText (label, r.withY (r.getBottom() + 2.f).withHeight (14.f * s).toNearestInt(), juce::Justification::centred);
    };
    const float mh = pOut.getHeight() - 76.f * s;
    meter ({ pOut.getX() + 22 * s, pOut.getY() + 38 * s, 10 * s, mh }, proc.inLevel.load(), "IN");
    meter ({ pOut.getRight() - 32 * s, pOut.getY() + 38 * s, 10 * s, mh }, proc.outLevel.load(), "OUT");
}

void GateDeEssEditor::resized()
{
    const float s = getWidth() / 960.f;
    auto R = [&] (float x, float y, float w, float h) { return juce::Rectangle<float> (x * s, y * s, w * s, h * s); };
    auto I = [] (juce::Rectangle<float> r) { return r.toNearestInt(); };

    auto top = getLocalBounds().removeFromTop ((int) (48 * s)).reduced ((int) (12 * s), (int) (8 * s));
    save.setBounds (top.removeFromRight ((int) (60 * s))); top.removeFromRight (4);
    next.setBounds (top.removeFromRight ((int) (30 * s))); prev.setBounds (top.removeFromRight ((int) (30 * s)));
    presetBox.setBounds (top.removeFromRight ((int) (240 * s)).reduced (4, 0));

    pDn = R (12, 56, 460, 274); pGt = R (480, 56, 468, 274);
    pDb = R (12, 338, 228, 234); pDs = R (248, 338, 452, 234); pOut = R (708, 338, 240, 234);

    auto place = [&] (Knob& k, juce::Rectangle<int> r)
    {
        k.name.setBounds (r.removeFromTop ((int) (18 * s))); k.value.setBounds (r.removeFromBottom ((int) (18 * s))); k.s.setBounds (r);
        k.name.setFont (juce::FontOptions (11.5f * s, juce::Font::bold)); k.value.setFont (juce::FontOptions (12.f * s));
    };
    auto header = [&] (juce::Rectangle<float> panel, juce::ToggleButton& on) { on.setBounds (I ({ panel.getX() + 10 * s, panel.getY() + 5 * s, 44 * s, 20 * s })); };

    // denoise
    header (pDn, dnOn);
    dnLearn.setBounds (I ({ pDn.getRight() - 70 * s, pDn.getY() + 5 * s, 60 * s, 20 * s }));
    dnSource.setBounds (I ({ pDn.getRight() - 170 * s, pDn.getY() + 5 * s, 94 * s, 20 * s }));
    spectrumArea = { pDn.getX() + 12 * s, pDn.getY() + 36 * s, pDn.getWidth() - 24 * s, 100 * s };
    {
        auto row = juce::Rectangle<float> (pDn.getX() + 8 * s, pDn.getY() + 142 * s, pDn.getWidth() - 16 * s, 100 * s).toNearestInt();
        const int cw = row.getWidth() / 3;
        place (dnAmount, row.removeFromLeft (cw)); place (dnSens, row.removeFromLeft (cw)); place (dnSmooth, row);
    }
    // gate
    header (pGt, gtOn);
    gtListen.setBounds (I ({ pGt.getRight() - 70 * s, pGt.getY() + 5 * s, 60 * s, 20 * s }));
    gtMode.setBounds (I ({ pGt.getRight() - 170 * s, pGt.getY() + 5 * s, 94 * s, 20 * s }));
    {
        auto body = juce::Rectangle<float> (pGt.getX() + 8 * s, pGt.getY() + 32 * s, pGt.getWidth() - 16 * s, 200 * s).toNearestInt();
        auto row1 = body.removeFromTop (body.getHeight() / 2), row2 = body;
        Knob* a[] = { &gtThresh, &gtRatio, &gtRange, &gtAttack, &gtHold };
        Knob* b[] = { &gtRelease, &gtHyst, &gtHp, &gtLp };
        const int cw = row1.getWidth() / 5;
        for (auto* k : a) place (*k, row1.removeFromLeft (cw));
        for (auto* k : b) place (*k, row2.removeFromLeft (cw));
    }
    // de-breath
    header (pDb, dbOn);
    {
        auto row = juce::Rectangle<float> (pDb.getX() + 8 * s, pDb.getY() + 52 * s, pDb.getWidth() - 16 * s, 130 * s).toNearestInt();
        const int cw = row.getWidth() / 2;
        place (dbAmount, row.removeFromLeft (cw)); place (dbThresh, row);
    }
    // de-ess
    header (pDs, dsOn);
    dsListen.setBounds (I ({ pDs.getRight() - 70 * s, pDs.getY() + 5 * s, 60 * s, 20 * s }));
    dsMode.setBounds (I ({ pDs.getRight() - 180 * s, pDs.getY() + 5 * s, 104 * s, 20 * s }));
    {
        auto row = juce::Rectangle<float> (pDs.getX() + 8 * s, pDs.getY() + 52 * s, pDs.getWidth() - 16 * s, 130 * s).toNearestInt();
        const int cw = row.getWidth() / 4;
        place (dsFreq, row.removeFromLeft (cw)); place (dsWidth, row.removeFromLeft (cw)); place (dsThresh, row.removeFromLeft (cw)); place (dsRange, row);
    }
    // output
    place (output, I ({ pOut.getX() + 62 * s, pOut.getY() + 70 * s, pOut.getWidth() - 124 * s, 120 * s }));

    help.setBounds (getLocalBounds().removeFromBottom ((int) (26 * s)));
}
