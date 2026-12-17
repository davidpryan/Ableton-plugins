#include "PluginEditor.h"

static const juce::Colour wood1 (0xff3b2416), wood2 (0xff1c110a), cream (0xffefe3c6), amber (0xfff2a33a);

// ---------------- Drawbar ----------------
Drawbar::Drawbar (juce::RangedAudioParameter& p, int idx, const juce::String& lbl)
    : param (p), att (p, [this] (float v) { level = juce::roundToInt (v); repaint(); }), index (idx), label (lbl)
{
    att.sendInitialUpdate();
    setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    setTooltip ("Drawbar " + lbl + ". Drag down to pull it out (louder), up to push it in. Double-click to reset.");
}

int Drawbar::levelAt (int y) const
{
    const float top = 4.f, h = (float) getHeight() - 40.f;
    return juce::jlimit (0, 8, juce::roundToInt (8.f * ((float) y - top) / h));
}
void Drawbar::setLevel (int v, bool gesture)
{
    if (gesture) att.setValueAsPartOfGesture ((float) v); else att.setValueAsCompleteGesture ((float) v);
}
void Drawbar::mouseDown (const juce::MouseEvent& e) { att.beginGesture(); setLevel (levelAt (e.y), true); }
void Drawbar::mouseDrag (const juce::MouseEvent& e) { setLevel (levelAt (e.y), true); }
void Drawbar::mouseUp (const juce::MouseEvent&) { att.endGesture(); }
void Drawbar::mouseDoubleClick (const juce::MouseEvent&) { setLevel (index < 3 ? 8 : 0, false); }
void Drawbar::mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails& w)
{
    const int step = w.deltaY > 0 ? -1 : (w.deltaY < 0 ? 1 : 0);   // wheel up pushes in
    if (step != 0) setLevel (juce::jlimit (0, 8, level + step), false);
}

void Drawbar::paint (juce::Graphics& g)
{
    // Registration colours: 16' and 5 1/3' brown, 8'/4'/2'/1' white, the mutations black.
    const bool brown = index < 2, black = index == 4 || index == 6 || index == 7;
    const juce::Colour body = brown ? juce::Colour (0xff7a4a2b) : black ? juce::Colour (0xff161412) : juce::Colour (0xfff2ede0);
    auto b = getLocalBounds().toFloat().reduced (4.f, 0.f);
    const float top = 4.f, h = b.getHeight() - 40.f, cx = b.getCentreX();
    g.setColour (juce::Colours::black.withAlpha (0.5f)); g.fillRoundedRectangle (cx - 4.f, top, 8.f, h + 6.f, 3.f);   // slot
    const float y = top + h * (float) level / 8.f;
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    for (int i = 0; i <= 8; ++i)
    {
        const float ty = top + h * (float) i / 8.f;
        g.drawHorizontalLine ((int) ty, b.getX() + 2.f, cx - 6.f);
    }
    g.setColour (body.darker (0.3f)); g.fillRect (cx - 3.f, top, 6.f, y - top + 2.f);      // pulled-out rod
    g.setGradientFill (juce::ColourGradient (body.brighter (0.1f), cx - 14.f, 0.f, body.darker (0.4f), cx + 14.f, 0.f, false));
    g.fillRoundedRectangle (cx - 14.f, y, 28.f, 30.f, 3.f);                                  // knob end
    g.setColour (juce::Colours::black.withAlpha (0.35f)); g.drawRoundedRectangle (cx - 14.f, y, 28.f, 30.f, 3.f, 1.f);
    g.setColour (black || brown ? juce::Colours::white : juce::Colours::black);
    g.setFont (juce::FontOptions (13.f, juce::Font::bold));
    g.drawText (juce::String (level), (int) (cx - 14), (int) y + 6, 28, 18, juce::Justification::centred);
    g.setColour (cream.withAlpha (0.85f)); g.setFont (juce::FontOptions (12.f));
    g.drawText (label, getLocalBounds().removeFromBottom (16), juce::Justification::centred);
}

// ---------------- Editor ----------------
void TonewheelEditor::addKnob (Knob& k, const juce::String& id, const juce::String& title, const juce::String& tip)
{
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.s.setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
    k.s.setColour (juce::Slider::rotarySliderFillColourId, amber);
    k.s.setColour (juce::Slider::thumbColourId, cream);
    k.s.setTooltip (tip);
    auto* prm = proc.apvts.getParameter (id);
    k.s.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    k.s.onValueChange = [&k, prm] { k.value.setText (prm->getCurrentValueAsText(), juce::dontSendNotification); };
    k.name.setText (title, juce::dontSendNotification); k.name.setJustificationType (juce::Justification::centred);
    k.name.setColour (juce::Label::textColourId, cream.withAlpha (0.85f));
    k.value.setJustificationType (juce::Justification::centred); k.value.setColour (juce::Label::textColourId, amber);
    addAndMakeVisible (k.s); addAndMakeVisible (k.name); addAndMakeVisible (k.value);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    k.value.setText (prm->getCurrentValueAsText(), juce::dontSendNotification);
}

void TonewheelEditor::addChoice (juce::ComboBox& box, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& att,
                                 const juce::String& id, const juce::String& tip)
{
    if (auto* c = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) box.addItemList (c->choices, 1);
    box.setTooltip (tip);
    addAndMakeVisible (box);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, box);
}

TonewheelEditor::TonewheelEditor (TonewheelProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    for (int i = 0; i < tw::NumDrawbars; ++i)
    {
        auto* prm = proc.apvts.getParameter ("draw" + juce::String (i + 1));
        bars.add (new Drawbar (*prm, i, tw::drawbarName (i)));
        addAndMakeVisible (bars.getLast());
    }
    addKnob (click, "click", "KEY CLICK", "Percussive click at the start of each note, like worn contacts on a real organ.");
    addKnob (drive, "drive", "DRIVE", "Tube preamp overdrive ahead of the rotary speaker.");
    addKnob (horn, "horn", "HORN", "Level of the treble horn rotor.");
    addKnob (drum, "drum", "DRUM", "Level of the bass drum rotor.");
    addKnob (width, "width", "MIC WIDTH", "Angle between the two virtual microphones. 0 is mono, 100% is wide stereo.");
    addKnob (rotMix, "rotMix", "ROTARY MIX", "Blend between the dry organ and the rotary speaker.");
    addKnob (output, "output", "OUTPUT", "Output level in dB.");

    addChoice (percBox, percAtt, "perc", "Percussion harmonic: 2nd (4') or 3rd (2 2/3'). Single-triggered, and it turns the 1' drawbar off like a real organ.");
    addChoice (decayBox, decayAtt, "percDecay", "Percussion decay time.");
    addChoice (volBox, volAtt, "percVol", "Percussion volume.");
    addChoice (vibBox, vibAtt, "vib", "Scanner vibrato (V1-V3) or chorus (C1-C3). 1 is shallow, 3 is deep.");
    addChoice (speedBox, speedAtt, "speed", "Rotary speed. Slow is chorale, Fast is tremolo; the rotors speed up and slow down gradually. With Slow selected, the mod wheel (CC1) switches to Fast.");
    addAndMakeVisible (rotaryBtn); rotaryBtn.setTooltip ("Rotary speaker on or off.");
    rotaryBtn.setColour (juce::ToggleButton::textColourId, cream);
    rotaryAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "rotary", rotaryBtn);

    for (auto* l : { &percLbl, &vibLbl, &speedLbl }) { l->setColour (juce::Label::textColourId, cream.withAlpha (0.8f)); l->setJustificationType (juce::Justification::centredLeft); addAndMakeVisible (l); }
    percLbl.setText ("PERCUSSION", juce::dontSendNotification);
    vibLbl.setText ("VIBRATO / CHORUS", juce::dontSendNotification);
    speedLbl.setText ("ROTARY SPEED", juce::dontSendNotification);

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
    help.setColour (juce::Label::textColourId, cream.withAlpha (0.55f)); help.setFont (juce::FontOptions (12.f));
    help.setJustificationType (juce::Justification::centred);
    help.setText ("Hover a control for help. Drag a drawbar down to pull it out.", juce::dontSendNotification);
    addAndMakeVisible (help);

    setResizable (true, true); setResizeLimits (640, 400, 1500, 940);
    getConstrainer()->setFixedAspectRatio (1.8);
    setSize (900, 500);
    startTimerHz (30);
}

void TonewheelEditor::timerCallback()
{
    repaint (rotorArea.expanded (10));
    repaint (getWidth() - 30, 0, 30, getHeight());
}

void TonewheelEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = tw::getFactoryPresets();
    auto* menu = presetBox.getRootMenu();
    std::vector<juce::String> cats;
    for (auto& p : all) if (std::find (cats.begin(), cats.end(), juce::String (p.category)) == cats.end()) cats.push_back (p.category);
    for (auto& c : cats)
    {
        juce::PopupMenu sub;
        for (size_t i = 0; i < all.size(); ++i) if (c == all[i].category) sub.addItem ((int) i + 1, all[i].name);
        menu->addSubMenu (c, sub);
    }
    auto u = proc.listUserPresets();
    if (u.size() > 0) { juce::PopupMenu um; for (int i = 0; i < u.size(); ++i) um.addItem (1000 + i, u[i]); menu->addSubMenu ("User", um); }
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void TonewheelEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void TonewheelEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (wood1, 0, 0, wood2, 0, (float) getHeight(), false)); g.fillAll();
    const float s = getWidth() / 900.f;
    g.setColour (cream); g.setFont (juce::FontOptions (24.f * s, juce::Font::bold));
    g.drawText ("TONEWHEEL", (int) (20 * s), (int) (10 * s), (int) (200 * s), (int) (32 * s), juce::Justification::left);

    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (barsArea.toFloat(), 8.f);

    // Rotor view: top-down horn and drum, arm pointing along the current phase
    auto r = rotorArea.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (r, 8.f);
    auto drawRotor = [&] (juce::Rectangle<float> a, float phase, float radiusScale, const char* name)
    {
        const float rad = juce::jmin (a.getWidth(), a.getHeight()) * 0.5f * radiusScale, cx = a.getCentreX(), cy = a.getCentreY() - 6.f * s;
        g.setColour (cream.withAlpha (0.15f)); g.drawEllipse (cx - rad, cy - rad, rad * 2, rad * 2, 1.5f);
        const float ang = phase * juce::MathConstants<float>::twoPi;
        const float x = cx + std::sin (ang) * rad, y = cy - std::cos (ang) * rad;
        g.setColour (amber.withAlpha (0.4f)); g.drawLine (cx, cy, x, y, 3.f);
        g.setColour (amber); g.fillEllipse (x - 5.f * s, y - 5.f * s, 10.f * s, 10.f * s);
        g.setColour (cream.withAlpha (0.7f)); g.setFont (juce::FontOptions (11.f * s));
        g.drawText (name, juce::Rectangle<float> (a.getX(), a.getBottom() - 16.f * s, a.getWidth(), 14.f * s), juce::Justification::centred);
    };
    drawRotor (r.removeFromLeft (r.getWidth() * 0.5f), proc.hornPhase(), 0.7f, "HORN");
    drawRotor (r, proc.drumPhase(), 0.9f, "DRUM");

    const float o = proc.outLevel();
    juce::Rectangle<float> rc ((float) getWidth() - 22.f * s, 60.f * s, 8.f * s, (float) getHeight() - 110.f * s);
    g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (rc, 3.f);
    const float h = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (o, -60.f) + 60.f) / 60.f) * rc.getHeight();
    g.setColour (amber); g.fillRoundedRectangle (rc.withTop (rc.getBottom() - h), 3.f);
}

void TonewheelEditor::resized()
{
    const float s = getWidth() / 900.f;
    auto top = getLocalBounds().removeFromTop ((int) (50 * s)).reduced ((int) (12 * s), (int) (9 * s));
    save.setBounds (top.removeFromRight ((int) (60 * s))); top.removeFromRight (4);
    next.setBounds (top.removeFromRight ((int) (30 * s))); prev.setBounds (top.removeFromRight ((int) (30 * s)));
    presetBox.setBounds (top.removeFromRight ((int) (230 * s)).reduced (4, 0));

    auto area = getLocalBounds().withTrimmedTop ((int) (56 * s)).withTrimmedBottom ((int) (28 * s)).withTrimmedRight ((int) (34 * s)).reduced ((int) (14 * s));
    auto left = area.removeFromLeft ((int) (area.getWidth() * 0.5f));
    barsArea = left;
    auto bw = left.reduced ((int) (6 * s), (int) (6 * s));
    const int cw = bw.getWidth() / tw::NumDrawbars;
    for (auto* b : bars) b->setBounds (bw.removeFromLeft (cw));

    area.removeFromLeft ((int) (10 * s));
    auto row0 = area.removeFromTop ((int) (area.getHeight() * 0.42f));
    rotorArea = row0.removeFromRight ((int) (row0.getWidth() * 0.45f)).reduced ((int) (4 * s));
    // choice boxes
    const int rh = (int) (26 * s), lw = (int) (118 * s);
    auto rowA = row0.removeFromTop (rh + 4); percLbl.setBounds (rowA.removeFromLeft (lw)); percBox.setBounds (rowA.reduced (2));
    auto rowB = row0.removeFromTop (rh + 4); rowB.removeFromLeft (lw);
    decayBox.setBounds (rowB.removeFromLeft (rowB.getWidth() / 2).reduced (2)); volBox.setBounds (rowB.reduced (2));
    auto rowC = row0.removeFromTop (rh + 4); vibLbl.setBounds (rowC.removeFromLeft (lw)); vibBox.setBounds (rowC.reduced (2));
    auto rowD = row0.removeFromTop (rh + 4); speedLbl.setBounds (rowD.removeFromLeft (lw));
    rotaryBtn.setBounds (rowD.removeFromRight ((int) (80 * s))); speedBox.setBounds (rowD.reduced (2));
    for (auto* l : { &percLbl, &vibLbl, &speedLbl }) l->setFont (juce::FontOptions (11.f * s, juce::Font::bold));

    auto place = [&] (Knob& k, juce::Rectangle<int> r)
    {
        k.name.setBounds (r.removeFromTop ((int) (18 * s))); k.value.setBounds (r.removeFromBottom ((int) (18 * s))); k.s.setBounds (r);
        k.name.setFont (juce::FontOptions (12.f * s, juce::Font::bold)); k.value.setFont (juce::FontOptions (12.f * s));
    };
    auto knobs = area;
    auto r1 = knobs.removeFromTop (knobs.getHeight() / 2), r2 = knobs;
    Knob* a[] = { &click, &drive, &output };
    Knob* b[] = { &horn, &drum, &width, &rotMix };
    const int c1 = r1.getWidth() / 3, c2 = r2.getWidth() / 4;
    for (auto* k : a) place (*k, r1.removeFromLeft (c1));
    for (auto* k : b) place (*k, r2.removeFromLeft (c2));
    help.setBounds (getLocalBounds().removeFromBottom ((int) (26 * s)));
}
