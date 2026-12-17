#include "PluginEditor.h"

namespace
{
const juce::Colour bg1 (0xff0f1416), bg2 (0xff1c262b), panel (0xff182024), ink (0xffe6efe0);
const juce::Colour cOsc (0xff7fe08a), cEnv (0xffe8c547), cPitch (0xff6cc5d9), cLofi (0xffe0874a);
const juce::Colour cArp (0xffd96ab5), cOut (0xff9b8be0);
constexpr int kBaseW = 1000, kBaseH = 640;
}

CsLookAndFeel::CsLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff25313a));
    setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.12f));
    setColour (juce::ComboBox::textColourId, ink);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1a2328));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, cOsc.withAlpha (0.45f));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff25313a));
    setColour (juce::TextButton::textColourOffId, ink);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff0b0f11));
    setColour (juce::TooltipWindow::textColourId, ink);
}

void CsLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const float ang = a0 + pos * (a1 - a0), th = juce::jmax (2.5f, r * 0.12f);
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId);
    juce::Path track; track.addCentredArc (cx, cy, r - th, r - th, 0, a0, a1, true);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float zero = s.getMinimum() < 0 && s.getMaximum() > 0 ? (float) s.valueToProportionOfLength (0.0) : 0.f;
    juce::Path val; val.addCentredArc (cx, cy, r - th, r - th, 0, a0 + zero * (a1 - a0), ang, true);
    g.setColour (col);
    g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float ir = r - th * 2.3f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff48535c), cx, cy - ir, juce::Colour (0xff14191c), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.5f, -ir, 3.f, ir * 0.6f, 1.2f);
    g.setColour (ink); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
}

void CsLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.f);
    const bool on = b.getToggleState();
    const auto col = b.findColour (juce::ToggleButton::tickColourId);
    g.setColour (on ? col.withAlpha (0.25f) : juce::Colours::white.withAlpha (highlighted ? 0.08f : 0.04f));
    g.fillRoundedRectangle (r, 4.f);
    g.setColour (on ? col : juce::Colours::white.withAlpha (0.2f));
    g.drawRoundedRectangle (r, 4.f, 1.f);
    const float d = juce::jmin (8.f, r.getHeight() * 0.4f);
    auto led = juce::Rectangle<float> (r.getX() + 6.f, r.getCentreY() - d * 0.5f, d, d);
    g.setColour (on ? col : juce::Colours::black.withAlpha (0.5f)); g.fillEllipse (led);
    g.setColour (ink.withAlpha (on ? 1.f : 0.6f));
    g.setFont (juce::FontOptions (juce::jmin (13.f, r.getHeight() * 0.55f), juce::Font::bold));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (d + 10.f), juce::Justification::centredLeft);
}

// ------------------------------------------------------------------------------------------------
ChipSynthEditor::Knob& ChipSynthEditor::knob (const char* id, const juce::String& title, const juce::String& tip, juce::Colour c)
{
    knobs.push_back (std::make_unique<Knob>());
    auto& k = *knobs.back();
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k.s.setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
    k.s.setColour (juce::Slider::rotarySliderFillColourId, c);
    k.s.setTooltip (tip);
    auto* prm = proc.apvts.getParameter (id);
    k.att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    k.s.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    k.s.onValueChange = [&k, prm] { k.value.setText (prm->getCurrentValueAsText(), juce::dontSendNotification); };
    k.name.setText (title, juce::dontSendNotification); k.name.setJustificationType (juce::Justification::centred);
    k.name.setColour (juce::Label::textColourId, ink.withAlpha (0.75f));
    k.name.setInterceptsMouseClicks (false, false);
    k.value.setJustificationType (juce::Justification::centred); k.value.setColour (juce::Label::textColourId, c.brighter (0.3f));
    k.value.setInterceptsMouseClicks (false, false);
    k.value.setText (prm->getCurrentValueAsText(), juce::dontSendNotification);
    addAndMakeVisible (k.s); addAndMakeVisible (k.name); addAndMakeVisible (k.value);
    return k;
}

ChipSynthEditor::Toggle& ChipSynthEditor::toggle (const char* id, const juce::String& text, const juce::String& tip, juce::Colour c)
{
    toggles.push_back (std::make_unique<Toggle>());
    auto& t = *toggles.back();
    t.b.setButtonText (text); t.b.setTooltip (tip);
    t.b.setColour (juce::ToggleButton::tickColourId, c);
    t.att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, t.b);
    addAndMakeVisible (t.b);
    return t;
}

ChipSynthEditor::Combo& ChipSynthEditor::combo (const char* id, const juce::String& title, const juce::String& tip)
{
    combos.push_back (std::make_unique<Combo>());
    auto& c = *combos.back();
    if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.c.addItemList (ch->choices, 1);
    c.c.setTooltip (tip);
    c.att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.c);
    c.name.setText (title, juce::dontSendNotification); c.name.setJustificationType (juce::Justification::centred);
    c.name.setColour (juce::Label::textColourId, ink.withAlpha (0.75f));
    addAndMakeVisible (c.c); addAndMakeVisible (c.name);
    return c;
}

ChipSynthEditor::ChipSynthEditor (ChipSynthProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    auto K = [] (Section& s, Knob& k, int col, int row) { s.cells.push_back ({ &k, nullptr, nullptr, col, row }); };
    auto C = [] (Section& s, Combo& c, int col, int row) { s.cells.push_back ({ nullptr, &c, nullptr, col, row }); };
    auto T = [] (Section& s, Toggle& t, int col, int row) { s.cells.push_back ({ nullptr, nullptr, &t, col, row }); };

    {
        Section s { "OSCILLATOR", cOsc, 4 };
        C (s, combo ("wave", "Wave", "Pulse, triangle, or the two LFSR noise modes (long = hiss, short = metallic buzz)."), 0, 0);
        K (s, knob ("duty", "Duty", "Pulse width. The classic chip duties are 12.5, 25, 50 and 75 %.", cOsc), 1, 0);
        K (s, knob ("pwmdepth", "PWM Depth", "Sweeps the duty back and forth. Off in Authentic mode.", cOsc), 2, 0);
        K (s, knob ("pwmrate", "PWM Rate", "Speed of the duty sweep.", cOsc), 3, 0);
        K (s, knob ("sub", "Sub Tri", "Mixes in a triangle one octave down.", cOsc), 0, 1);
        K (s, knob ("tune", "Tune", "Transpose in semitones.", cOsc), 1, 1);
        K (s, knob ("fine", "Fine", "Fine tune in cents.", cOsc), 2, 1);
        T (s, toggle ("authentic", "Authentic", "Snaps the duty to 12.5/25/50/75 %, steps the triangle and the envelope to 4 bits, and drops anti-aliasing, like the real hardware.", cOsc), 3, 1);
        rowA.push_back (std::move (s));
    }
    {
        Section s { "ENVELOPE", cEnv, 2 };
        K (s, knob ("attack", "Attack", "Time to full level.", cEnv), 0, 0);
        K (s, knob ("decay", "Decay", "Time from full level down to Sustain.", cEnv), 1, 0);
        K (s, knob ("sustain", "Sustain", "Level held while the key is down. At zero the note dies after the decay (plucks, drums, effects).", cEnv), 0, 1);
        K (s, knob ("release", "Release", "Fade-out time after the key is released.", cEnv), 1, 1);
        rowB.push_back (std::move (s));
    }
    {
        Section s { "PITCH", cPitch, 3 };
        K (s, knob ("slide", "Slide", "Pitch envelope: every note starts this many semitones away and slides to pitch. Big values make kicks and laser zaps.", cPitch), 0, 0);
        K (s, knob ("slidetime", "Slide Time", "How long the slide takes.", cPitch), 1, 0);
        K (s, knob ("glide", "Glide", "Portamento between notes. Mono mode only.", cPitch), 2, 0);
        K (s, knob ("vibdepth", "Vibrato", "Vibrato depth in cents. The mod wheel adds more.", cPitch), 0, 1);
        K (s, knob ("vibrate", "Vib Rate", "Vibrato speed.", cPitch), 1, 1);
        K (s, knob ("vibdelay", "Vib Delay", "Time before the vibrato fades in, like a held note on a chip lead.", cPitch), 2, 1);
        rowB.push_back (std::move (s));
    }
    {
        Section s { "LO-FI AND OUTPUT", cLofi, 3 };
        K (s, knob ("bits", "Bit Depth", "Quantises the output to this many bits.", cLofi), 0, 0);
        K (s, knob ("crushhz", "Sample Rate", "Sample-rate reduction (adds aliasing). Top setting is off.", cLofi), 1, 0);
        K (s, knob ("tone", "Tone", "Low-pass for taking the edge off. Top setting is off.", cLofi), 2, 0);
        C (s, combo ("voices", "Voices", "Mono (last note, with glide) or 2, 4 or 8 voices of polyphony."), 0, 1);
        K (s, knob ("volume", "Volume", "Output level.", cOut), 1, 1);
        rowB.push_back (std::move (s));
    }
    {
        Section s { "ARPEGGIATOR", cArp, 6, 1 };
        T (s, toggle ("arpon", "Arp On", "Plays the held keys one after another. Turn it up past 30 Hz for the classic fast 'chord' sound.", cArp), 0, 0);
        C (s, combo ("arpmode", "Mode", "Up, Down, Up/Down, Random, Played (order you pressed), or Chord (all at once each step)."), 1, 0);
        C (s, combo ("arprate", "Rate", "Free runs at Speed in Hz. The others follow the host tempo."), 2, 0);
        K (s, knob ("arphz", "Speed", "Step rate when Rate is Free.", cArp), 3, 0);
        K (s, knob ("arpoct", "Octaves", "Spreads the pattern over this many octaves.", cArp), 4, 0);
        K (s, knob ("arpgate", "Gate", "How much of each step the note is held.", cArp), 5, 0);
        rowC.push_back (std::move (s));
    }

    addAndMakeVisible (presetBox); addAndMakeVisible (prev); addAndMakeVisible (next); addAndMakeVisible (save);
    refreshPresetMenu();
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id >= 1 && id < 1000) proc.applyFactory (id - 1);
        else if (id >= 1000) proc.loadUserPreset (presetBox.getText());
    };
    prev.onClick = [this] { stepPreset (-1); };
    next.onClick = [this] { stepPreset (1); };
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
    help.setColour (juce::Label::textColourId, ink.withAlpha (0.5f)); help.setFont (juce::FontOptions (12.f));
    help.setJustificationType (juce::Justification::centred);
    help.setText ("Hover a control for help. Double-click a knob to reset it. For drums and effects set Sustain to zero and use Slide.", juce::dontSendNotification);
    addAndMakeVisible (help);

    setResizable (true, true);
    setResizeLimits (800, 512, 1900, 1216);
    getConstrainer()->setFixedAspectRatio ((double) kBaseW / kBaseH);
    setSize (kBaseW, kBaseH);
    startTimerHz (30);
}

ChipSynthEditor::~ChipSynthEditor() { setLookAndFeel (nullptr); }

void ChipSynthEditor::timerCallback()
{
    const float v = proc.outLevel();
    mOut = v > mOut ? v : mOut * 0.85f + v * 0.15f;
    if (! presetBox.isPopupActive() && presetBox.getText() != proc.currentPresetName)
        presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
    repaint (scopeArea.expanded (4));
}

void ChipSynthEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = cs::getFactoryPresets();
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

void ChipSynthEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void ChipSynthEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    const float s = (float) getWidth() / kBaseW;
    g.setColour (ink); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("CHIP SYNTH", juce::roundToInt (18 * s), juce::roundToInt (10 * s), juce::roundToInt (200 * s), juce::roundToInt (28 * s), juce::Justification::left);
    g.setColour (ink.withAlpha (0.45f)); g.setFont (juce::FontOptions (11.f * s));
    g.drawText ("8-bit pulse, triangle and noise", juce::roundToInt (170 * s), juce::roundToInt (16 * s), juce::roundToInt (260 * s), juce::roundToInt (20 * s), juce::Justification::left);

    auto drawRow = [&] (const std::vector<Section>& row)
    {
        for (auto& sec : row)
        {
            auto b = sec.bounds.toFloat();
            g.setColour (panel); g.fillRoundedRectangle (b, 7.f * s);
            g.setColour (sec.colour.withAlpha (0.35f)); g.drawRoundedRectangle (b, 7.f * s, 1.f);
            g.setColour (sec.colour); g.setFont (juce::FontOptions (12.f * s, juce::Font::bold));
            g.drawText (sec.title, sec.bounds.getX() + juce::roundToInt (10 * s), sec.bounds.getY() + juce::roundToInt (5 * s),
                        sec.bounds.getWidth() - juce::roundToInt (20 * s), juce::roundToInt (16 * s), juce::Justification::left);
        }
    };
    drawRow (rowA); drawRow (rowB); drawRow (rowC);

    // scope: one cycle of the current wave (twice) and the envelope shape
    const auto p = proc.readParams();
    auto sb = scopeArea.toFloat();
    g.setColour (panel); g.fillRoundedRectangle (sb, 7.f * s);
    g.setColour (cOsc.withAlpha (0.35f)); g.drawRoundedRectangle (sb, 7.f * s, 1.f);
    g.setColour (cOsc); g.setFont (juce::FontOptions (12.f * s, juce::Font::bold));
    g.drawText ("WAVE", scopeArea.getX() + juce::roundToInt (10 * s), scopeArea.getY() + juce::roundToInt (5 * s), 100, juce::roundToInt (16 * s), juce::Justification::left);

    auto wave = sb.reduced (12.f * s, 0).withTrimmedTop (24.f * s).withTrimmedBottom (sb.getHeight() * 0.5f + 2.f * s);
    {
        constexpr int N = 64;
        float cyc[N]; cs::previewCycle (p, cyc, N);
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawHorizontalLine ((int) wave.getCentreY(), wave.getX(), wave.getRight());
        juce::Path path;
        for (int i = 0; i <= 2 * N; ++i)
        {
            const float x = wave.getX() + wave.getWidth() * (float) i / (float) (2 * N);
            const float y = wave.getCentreY() - cyc[i % N] * wave.getHeight() * 0.42f;
            if (i == 0) path.startNewSubPath (x, y);
            else if (p.wave == 1 && ! p.authentic) path.lineTo (x, y);
            else { path.lineTo (x, path.getCurrentPosition().y); path.lineTo (x, y); }
        }
        g.setColour (cOsc); g.strokePath (path, juce::PathStrokeType (1.8f * s));
    }
    auto env = sb.reduced (12.f * s, 0).withTrimmedTop (sb.getHeight() * 0.5f + 10.f * s).withTrimmedBottom (14.f * s);
    {
        g.setColour (cEnv); g.setFont (juce::FontOptions (12.f * s, juce::Font::bold));
        g.drawText ("ENVELOPE", juce::Rectangle<float> (env.getX(), env.getY() - 16.f * s, 120.f, 14.f * s).toNearestInt(), juce::Justification::left);
        const float a = std::sqrt (p.attackMs), d = std::sqrt (p.decayMs), r = std::sqrt (p.releaseMs), hold = 22.f;
        const float tot = a + d + hold + r;
        const float xa = env.getX() + env.getWidth() * a / tot, xd = xa + env.getWidth() * d / tot,
                    xs = xd + env.getWidth() * hold / tot, xr = env.getRight();
        const float yb = env.getBottom(), yt = env.getY() + 2.f, ys = yb - p.sustain * (yb - yt);
        juce::Path e; e.startNewSubPath (env.getX(), yb); e.lineTo (xa, yt); e.lineTo (xd, ys); e.lineTo (xs, ys); e.lineTo (xr, yb);
        g.setColour (cEnv.withAlpha (0.18f)); g.fillPath (e);
        g.setColour (cEnv); g.strokePath (e, juce::PathStrokeType (1.6f * s));
        auto m = juce::Rectangle<float> (sb.getRight() - 12.f * s, sb.getY() + 24.f * s, 5.f * s, sb.getHeight() - 38.f * s);
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (m, 2.f);
        const float lvl = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (mOut, -60.f) + 60.f) / 60.f);
        g.setColour (mOut > 0.98f ? cArp : cOsc); g.fillRoundedRectangle (m.withTop (m.getBottom() - lvl * m.getHeight()), 2.f);
    }
}

void ChipSynthEditor::resized()
{
    const float s = (float) getWidth() / kBaseW;
    auto S = [s] (float v) { return juce::roundToInt (v * s); };

    auto top = getLocalBounds().removeFromTop (S (48)).reduced (S (12), S (9));
    save.setBounds (top.removeFromRight (S (60))); top.removeFromRight (S (4));
    next.setBounds (top.removeFromRight (S (30))); prev.setBounds (top.removeFromRight (S (30)));
    presetBox.setBounds (top.removeFromRight (S (240)).reduced (S (4), 0));

    auto area = getLocalBounds().withTrimmedTop (S (50)).withTrimmedBottom (S (24)).reduced (S (12), 0);
    const int gap = S (8);
    auto a = area.removeFromTop (S (205)); area.removeFromTop (gap);
    auto b = area.removeFromTop (S (205)); area.removeFromTop (gap);
    auto c = area.removeFromTop (S (118));
    scopeArea = a.removeFromRight (S (260)); a.removeFromRight (gap);

    auto layoutRow = [&] (std::vector<Section>& row, juce::Rectangle<int> rr)
    {
        int totalCols = 0; for (auto& sec : row) totalCols += sec.cols;
        const float colW = (float) (rr.getWidth() - gap * ((int) row.size() - 1)) / (float) totalCols;
        float x = (float) rr.getX();
        for (auto& sec : row)
        {
            const int w = juce::roundToInt (colW * (float) sec.cols);
            sec.bounds = juce::Rectangle<int> (juce::roundToInt (x), rr.getY(), w, rr.getHeight());
            x += (float) w + (float) gap;
            auto inner = sec.bounds.reduced (S (4), S (4));
            inner.removeFromTop (S (22));
            const float cw = (float) inner.getWidth() / (float) sec.cols, rh = (float) inner.getHeight() / (float) sec.rows;
            for (auto& cell : sec.cells)
            {
                auto r = juce::Rectangle<float> ((float) inner.getX() + cw * (float) cell.col, (float) inner.getY() + rh * (float) cell.row, cw * (float) cell.span, rh).toNearestInt();
                if (cell.knob != nullptr)
                {
                    auto& k = *cell.knob;
                    k.name.setBounds (r.removeFromTop (S (15)));
                    k.value.setBounds (r.removeFromBottom (S (15)));
                    k.s.setBounds (r);
                    k.name.setFont (juce::FontOptions (10.5f * s, juce::Font::bold));
                    k.value.setFont (juce::FontOptions (10.5f * s));
                }
                else if (cell.combo != nullptr)
                {
                    cell.combo->name.setBounds (r.removeFromTop (S (15)));
                    cell.combo->name.setFont (juce::FontOptions (10.5f * s, juce::Font::bold));
                    cell.combo->c.setBounds (r.withSizeKeepingCentre (r.getWidth() - S (8), juce::jmin (r.getHeight(), S (26))).translated (0, -S (8)));
                }
                else if (cell.toggle != nullptr)
                {
                    r.removeFromTop (S (15));
                    cell.toggle->b.setBounds (r.withSizeKeepingCentre (r.getWidth() - S (8), juce::jmin (r.getHeight(), S (28))).translated (0, -S (8)));
                }
            }
        }
    };
    layoutRow (rowA, a);
    layoutRow (rowB, b);
    layoutRow (rowC, c);

    help.setBounds (getLocalBounds().removeFromBottom (S (22)));
}
