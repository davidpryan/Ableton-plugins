#include "PluginEditor.h"

namespace
{
const juce::Colour bg1 (0xff0f1417), bg2 (0xff1b2630), panel (0xff18222b), accent (0xff5ee6c2), accent2 (0xffffb454), dim (0xff7d8b96);
}

ElLookAndFeel::ElLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff22303b));
    setColour (juce::ComboBox::textColourId, juce::Colours::white);
    setColour (juce::ComboBox::outlineColourId, juce::Colours::transparentBlack);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1b2630));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, accent.withAlpha (0.35f));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff22303b));
    setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff22303b));
    setColour (juce::TooltipWindow::textColourId, juce::Colours::white);
}

void ElLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (5.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const float ang = a0 + pos * (a1 - a0), th = juce::jmax (3.f, r * 0.13f);
    juce::Path track; track.addCentredArc (cx, cy, r - th, r - th, 0, a0, a1, true);
    g.setColour (juce::Colours::white.withAlpha (0.09f));
    g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float zero = s.getMinimum() < 0 ? (float) s.valueToProportionOfLength (0.0) : 0.f;
    juce::Path val; val.addCentredArc (cx, cy, r - th, r - th, 0, a0 + zero * (a1 - a0), ang, true);
    g.setGradientFill (juce::ColourGradient (accent, cx - r, cy, accent2, cx + r, cy, false));
    g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    const float ir = r - th * 2.2f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff33454f), cx, cy - ir, juce::Colour (0xff141c22), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -ir, 3.6f, ir * 0.45f, 1.5f);
    g.setColour (juce::Colours::white); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (accent.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

void ElLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (2.f);
    const bool on = b.getToggleState();
    const bool isStep = b.getComponentID() == "step";
    const bool lit = (bool) b.getProperties().getWithDefault ("lit", false);
    g.setColour (on ? (isStep ? accent.withAlpha (0.85f) : accent.withAlpha (0.25f)) : juce::Colours::white.withAlpha (0.06f));
    g.fillRoundedRectangle (r, isStep ? 4.f : 6.f);
    g.setColour (lit ? accent2 : (on ? accent : dim));
    g.drawRoundedRectangle (r, isStep ? 4.f : 6.f, lit ? 2.f : 1.2f);
    if (! isStep) { g.setColour (on ? juce::Colours::white : dim); g.setFont (13.f); g.drawText (b.getButtonText(), r, juce::Justification::centred); }
}

void ElLookAndFeel::drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c)
{
    auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.f);
    g.setColour (c.findColour (juce::ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 5.f);
    juce::Path tri; const float cx = (float) w - 12.f, cy = (float) h * 0.5f;
    tri.addTriangle (cx - 4, cy - 2, cx + 4, cy - 2, cx, cy + 3);
    g.setColour (accent); g.fillPath (tri);
}

void ElLookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& c, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.f);
    g.setColour (down ? accent.withAlpha (0.4f) : over ? c.brighter (0.15f) : c);
    g.fillRoundedRectangle (r, 5.f);
}

// ---------------- echo train view ----------------
void EchoTrainView::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colour (0xff10181e)); g.fillRoundedRectangle (r, 8.f);
    auto& a = proc.apvts;
    auto v = [&a] (const char* i) { return a.getRawParameterValue (i)->load(); };
    const bool sync = v ("sync") > 0.5f;
    const double bpm = proc.hostBpm.load();
    const double beats = echo::divisions()[(size_t) juce::jlimit (0, 13, (int) v ("note"))].beats;
    const double T = juce::jlimit (0.002, 4.0, sync ? beats * 60.0 / juce::jmax (30.0, bpm) : (double) v ("time") * 0.001);
    const float fb = juce::jlimit (0.f, 1.1f, v ("freeze") > 0.5f ? 1.f : v ("feedback"));
    const int md = (int) v ("mode");
    const float mix = v ("mix");
    const auto& rp = echo::rhythmPatterns()[(size_t) juce::jlimit (0, 7, (int) v ("pattern"))];
    const int nTaps = juce::jlimit (2, 8, juce::roundToInt (v ("taps")));
    const float spread = 1.f + 0.35f * v ("tapspread"), tilt = v ("taptilt");
    const int heads = (v ("head1") > 0.5f ? 1 : 0) | (v ("head2") > 0.5f ? 2 : 0) | (v ("head3") > 0.5f ? 4 : 0);
    const double span = juce::jlimit (0.6, 6.0, T * (md == 3 ? 7.0 : md == 4 ? std::pow ((double) nTaps, (double) spread) * 1.6 : md == 5 ? 9.0 : 6.5));

    auto area = r.reduced (10.f, 14.f); area.removeFromBottom (10.f);
    g.setColour (juce::Colours::white.withAlpha (0.08f));
    g.drawHorizontalLine ((int) area.getBottom(), area.getX(), area.getRight());
    auto bar = [&] (double t, float h, juce::Colour c)
    {
        if (t > span || h < 0.015f) return;
        const float x = area.getX() + (float) (t / span) * area.getWidth(), hh = juce::jlimit (0.f, 1.f, h) * area.getHeight();
        g.setColour (c.withAlpha (0.35f)); g.fillRoundedRectangle (x - 4.f, area.getBottom() - hh, 8.f, hh, 2.f);
        g.setColour (c); g.fillRoundedRectangle (x - 1.5f, area.getBottom() - hh, 3.f, hh, 1.5f);
    };
    bar (0.0, 1.f, juce::Colours::white);   // the dry hit
    const float wet = std::sin (mix * 0.5f * juce::MathConstants<float>::pi);
    if (md == 4)
    {
        float cyc = 1.f;
        const double cycLen = std::pow ((double) nTaps, (double) spread) * T;
        for (int c = 0; c < 4; ++c, cyc *= fb)
            for (int k = 1; k <= nTaps; ++k)
                bar (c * cycLen + std::pow ((double) k, (double) spread) * T, std::exp (-0.45f * tilt * (float) (k - 1)) * cyc * wet, k % 2 ? accent : accent2);
    }
    else if (md == 5)
    {
        const int mask = heads == 0 ? 1 : heads;
        static const float hg[3] = { 1.f, 0.9f, 0.8f };
        float cyc = 1.f; double cycLen = T;
        for (int h = 0; h < 3; ++h) if (mask & (1 << h)) cycLen = T * (h + 1);
        for (int c = 0; c < 6; ++c, cyc *= fb)
            for (int h = 0; h < 3; ++h)
                if (mask & (1 << h)) bar (c * cycLen + T * (h + 1), hg[h] * cyc * wet * 0.8f, h == 0 ? accent : h == 1 ? juce::Colours::white : accent2);
    }
    else if (md == 3)
    {
        float cyc = 1.f; double base = 0.0;
        for (int c = 0; c < 6 && base < span; ++c, cyc *= fb, base += rp.t[(size_t) (rp.taps - 1)].mult * T)
            for (int t = 0; t < rp.taps; ++t)
                bar (base + rp.t[(size_t) t].mult * T, rp.t[(size_t) t].gain * cyc * wet, rp.t[(size_t) t].pan < 0 ? accent : accent2);
    }
    else
    {
        float lvl = 1.f;
        for (int k = 1; k < 64; ++k, lvl *= fb)
        {
            const bool left = md == 1 ? (k % 2 == 1) : true;
            bar (T * k, lvl * wet, left ? accent : accent2);
            if (md == 2) bar (T * k * proc.apvts.getRawParameterValue ("ratio")->load(), lvl * wet * 0.85f, accent2);
            if (lvl < 0.01f) break;
        }
    }
    g.setColour (dim); g.setFont (12.f);
    g.drawText (juce::String (T * 1000.0, 0) + " ms" + (sync ? "  (synced)" : ""), getLocalBounds().reduced (10, 2), juce::Justification::topLeft);
    g.drawText ("echo train", getLocalBounds().reduced (10, 2), juce::Justification::topRight);
    const float lv = proc.outLevel.load();
    g.setColour (accent.withAlpha (0.7f));
    g.fillRoundedRectangle (r.getX() + 4.f, r.getBottom() - 6.f, juce::jlimit (0.f, 1.f, lv) * (r.getWidth() - 8.f), 3.f, 1.5f);
}

// ---------------- editor ----------------
EchoLabEditor::Knob* EchoLabEditor::find (const juce::String& id)
{
    for (auto& k : knobs) if (k.first == id) return k.second.get();
    return nullptr;
}

EchoLabEditor::Knob& EchoLabEditor::addKnob (const juce::String& id, const juce::String& title, const juce::String& tip)
{
    auto k = std::make_unique<Knob>();
    k->s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k->s.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    k->s.setRotaryParameters (juce::degreesToRadians (225.f), juce::degreesToRadians (495.f), true);
    k->s.setTooltip (tip);
    auto* par = proc.apvts.getParameter (id);
    k->s.setDoubleClickReturnValue (true, par->convertFrom0to1 (par->getDefaultValue()));
    auto* kp = k.get();
    k->s.onValueChange = [this, kp, id] { kp->value.setText (proc.apvts.getParameter (id)->getCurrentValueAsText(), juce::dontSendNotification); };
    k->name.setText (title, juce::dontSendNotification); k->name.setJustificationType (juce::Justification::centred);
    k->name.setColour (juce::Label::textColourId, juce::Colours::white.withAlpha (0.8f)); k->name.setFont (juce::FontOptions (12.f));
    k->value.setJustificationType (juce::Justification::centred); k->value.setColour (juce::Label::textColourId, accent); k->value.setFont (juce::FontOptions (12.f));
    addAndMakeVisible (k->s); addAndMakeVisible (k->name); addAndMakeVisible (k->value);
    k->att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->s);
    k->value.setText (par->getCurrentValueAsText(), juce::dontSendNotification);
    auto& ref = *k;
    knobs.emplace_back (id, std::move (k));
    return ref;
}

void EchoLabEditor::addCombo (juce::ComboBox& c, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& att, const juce::String& id, const juce::String& tip)
{
    auto* par = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id));
    // Unlabelled combos: make the two ambiguous ones self-describing ("16" -> "16 steps", "Send" -> "Gate Send").
    for (int i = 0; i < par->choices.size(); ++i)
        c.addItem (id == "gatelen" ? par->choices[i] + (i == 0 ? " step" : " steps")
                 : id == "gatetarget" ? "Gate " + par->choices[i] : par->choices[i], i + 1);
    c.setTooltip (tip);
    addAndMakeVisible (c);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c);
}

void EchoLabEditor::addToggle (juce::ToggleButton& b, std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>& att, const juce::String& id, const juce::String& tip)
{
    b.setTooltip (tip); addAndMakeVisible (b);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, b);
}

EchoLabEditor::EchoLabEditor (EchoLabProcessor& p) : AudioProcessorEditor (&p), proc (p), train (p)
{
    setLookAndFeel (&laf);
    addAndMakeVisible (train);

    addKnob ("time", "TIME", "Delay time in milliseconds when Sync is off.");
    addKnob ("feedback", "FEEDBACK", "How much of each echo feeds back. Above 100% the echoes build up and self-oscillate; the loop is soft-limited so it stays under control.");
    addKnob ("mix", "MIX", "Dry/wet balance.");
    addKnob ("output", "OUTPUT", "Output level in dB.");
    addKnob ("lowcut", "LOW CUT", "High-pass filter inside the echo loop. Each repeat gets thinner.");
    addKnob ("highcut", "HIGH CUT", "Low-pass filter inside the echo loop. Each repeat gets darker.");
    addKnob ("drive", "DRIVE", "Saturation in the loop (Tape, BBD and Analog styles).");
    addKnob ("age", "AGE", "Tape wear, BBD hiss and loss: darker repeats, more wow, flutter and noise.");
    addKnob ("moddepth", "MOD DEPTH", "Modulation of the delay time: chorus on BBD, wobble on Tape and Analog.");
    addKnob ("modrate", "MOD RATE", "Speed of the delay-time modulation.");
    addKnob ("width", "WIDTH", "Stereo width of the echoes.");
    addKnob ("ratio", "R RATIO", "Dual mode: the right-channel delay time as a multiple of the left.");
    addKnob ("duck", "DUCK", "Lowers the echoes while the input is playing, so they fill the gaps instead of clouding the phrase.");
    addKnob ("duckrel", "RELEASE", "How quickly the echoes come back after the input stops.");
    addKnob ("pitch", "PITCH", "Pitch shift applied to every repeat: +12 climbs an octave per echo, -12 descends.");
    addKnob ("random", "RANDOM", "Random pitch jumps from repeat to repeat (up to 12 semitones either way).");
    addKnob ("glitch", "GLITCH", "Chance that an echo stutters: a short slice of the delay line loops 2 to 4 times.");
    addKnob ("gatedepth", "DEPTH", "How far the gate closes (100% is silent).");
    addKnob ("gateatk", "ATTACK", "How fast the gate opens.");
    addKnob ("gaterel", "RELEASE", "How fast the gate closes.");

    addCombo (style, styleA, "style", "Digital: clean. Tape: wow, flutter, saturation. BBD: dark and chorused. Analog: warm and smooth.");
    addCombo (mode, modeA, "mode", "Stereo: both channels the same. Ping-Pong: echoes bounce left and right. Dual: right channel uses its own ratio. Rhythm: tap patterns. Multi-Tap: up to 8 taps you shape yourself. Space Echo: three tape heads and a spring. Dub: a resonant filter in the feedback loop.");
    addKnob ("taps", "TAPS", "Multi-Tap mode: how many taps (2 to 8). The last tap feeds back.");
    addKnob ("tapspread", "SPREAD", "Multi-Tap mode: 0 spaces the taps evenly; more stretches the later taps further out.");
    addKnob ("taptilt", "TILT", "Multi-Tap mode: negative makes later taps louder, positive makes them quieter.");
    addKnob ("spaceverb", "SPRING", "Space Echo mode: amount of spring-style reverb on the echoes.");
    addKnob ("shift", "FREQ SHIFT", "Moves every repeat by this many Hz (not semitones), so the echoes turn metallic and inharmonic. Works in every mode; 0 is off.");
    addKnob ("dubfreq", "DUB FILTER", "Dub mode: cutoff of the resonant low-pass in the feedback loop. Automate it for classic dub sweeps.");
    addKnob ("dubres", "RESONANCE", "Dub mode: resonance of the loop filter. High values with high feedback howl.");
    addKnob ("throwlen", "LENGTH", "How long a throw keeps the send open after you press Throw.");
    addKnob ("throwlevel", "BOOST", "Extra send level during a throw.");
    addKnob ("throwfb", "FEEDBACK", "Feedback is raised to at least this during a throw, so the thrown word repeats.");
    addToggle (head1, head1A, "head1", "Space Echo: play head 1 (1x the delay time).");
    addToggle (head2, head2A, "head2", "Space Echo: play head 2 (2x the delay time).");
    addToggle (head3, head3A, "head3", "Space Echo: play head 3 (3x the delay time).");
    addToggle (throwOnly, throwOnlyA, "throwonly", "Keep the echo send closed except during a throw, so only the words you throw are echoed.");
    throwBtn.setTooltip ("Throw the current word into the echo. Automate the Throw parameter in Live to place throws on the beat.");
    addAndMakeVisible (throwBtn);
    throwBtn.onClick = [this]
    {
        if (auto* q = proc.apvts.getParameter ("throw"))
        {
            q->beginChangeGesture(); q->setValueNotifyingHost (0.f); q->setValueNotifyingHost (1.f); q->endChangeGesture();
            throwOffAt = juce::Time::getMillisecondCounter() + (juce::uint32) juce::jmax (60.f, proc.apvts.getRawParameterValue ("throwlen")->load());
            if (throwOffAt == 0) throwOffAt = 1;
        }
    };
    addCombo (pattern, patternA, "pattern", "Rhythm mode: the tap pattern.");
    addCombo (note, noteA, "note", "Delay time when Sync is on.");
    addCombo (gateDiv, gateDivA, "gatediv", "Length of each gate step.");
    addCombo (gateLen, gateLenA, "gatelen", "Number of steps in the gate pattern.");
    addCombo (gateTarget, gateTargetA, "gatetarget", "Send: the gate chops what goes into the delay. Wet: the gate chops the echoes themselves.");
    addToggle (sync, syncA, "sync", "Lock the delay time to the host tempo.");
    addToggle (freeze, freezeA, "freeze", "Hold the current echoes forever and mute the input.");
    addToggle (reverse, reverseA, "reverse", "Play every repeat backwards.");
    addToggle (gate, gateA, "gate", "Switch the step gate on.");
    for (int i = 0; i < 16; ++i)
    {
        steps[i].setComponentID ("step");
        steps[i].setTooltip ("Gate step " + juce::String (i + 1));
        addAndMakeVisible (steps[i]);
        stepA[i] = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "g" + juce::String (i + 1), steps[i]);
    }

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
        juce::Component::SafePointer<EchoLabEditor> safe (this);   // the editor may close while the dialog is open
        w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
        {
            if (r == 1 && safe != nullptr) { safe->proc.saveUserPreset (w->getTextEditorContents ("n")); safe->refreshPresetMenu(); }
            delete w;
        }));
    };

    setSize (980, 830);
    startTimerHz (20);
}

EchoLabEditor::~EchoLabEditor()
{
    if (throwOffAt != 0)
        if (auto* q = proc.apvts.getParameter ("throw")) q->setValueNotifyingHost (0.f);
    setLookAndFeel (nullptr);
}

void EchoLabEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& menu = *presetBox.getRootMenu();
    menu.clear();
    auto& all = echolab::factoryPresets();
    juce::String cat; juce::PopupMenu sub; int id = 1;
    auto flush = [&] { if (cat.isNotEmpty()) menu.addSubMenu (cat, sub); sub = juce::PopupMenu(); };
    for (auto& pr : all)
    {
        if (cat != pr.category) { flush(); cat = pr.category; }
        sub.addItem (id++, pr.name);
    }
    flush();
    auto users = proc.listUserPresets();
    if (users.size() > 0)
    {
        juce::PopupMenu um; int uid = 1000;
        for (auto& u : users) um.addItem (uid++, u);
        menu.addSubMenu ("User", um);
    }
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void EchoLabEditor::stepPreset (int d)
{
    const int n = (int) echolab::factoryPresets().size();
    proc.applyFactory (((proc.currentPreset + d) % n + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void EchoLabEditor::timerCallback()
{
    if (presetBox.getText() != proc.currentPresetName && ! presetBox.isPopupActive())
        presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
    const int s = proc.gateStep.load();
    const bool on = gate.getToggleState();
    for (int i = 0; i < 16; ++i)
    {
        const bool lit = on && i == s;
        if ((bool) steps[i].getProperties().getWithDefault ("lit", false) != lit) { steps[i].getProperties().set ("lit", lit); steps[i].repaint(); }
    }
    const int mi = mode.getSelectedItemIndex();
    const bool rhythm = mi == 3, dual = mi == 2;
    for (auto* id : { "taps", "tapspread", "taptilt" }) if (auto* k = find (id)) k->s.setEnabled (mi == 4);
    for (auto* b : { &head1, &head2, &head3 }) b->setEnabled (mi == 5);
    if (auto* k = find ("spaceverb")) k->s.setEnabled (mi == 5);
    for (auto* id : { "dubfreq", "dubres" }) if (auto* k = find (id)) k->s.setEnabled (mi == 6);
    if (throwOffAt != 0 && (juce::int32) (juce::Time::getMillisecondCounter() - throwOffAt) >= 0)
    {
        throwOffAt = 0;
        if (auto* q = proc.apvts.getParameter ("throw")) { q->beginChangeGesture(); q->setValueNotifyingHost (0.f); q->endChangeGesture(); }
    }
    pattern.setEnabled (rhythm); if (auto* k = find ("ratio")) k->s.setEnabled (dual);
    note.setEnabled (sync.getToggleState());
    if (auto* k = find ("time")) k->s.setEnabled (! sync.getToggleState());
    for (auto& kv : knobs) if (kv.second) kv.second->value.setText (proc.apvts.getParameter (kv.first)->getCurrentValueAsText(), juce::dontSendNotification);
    train.repaint();
}

void EchoLabEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false));
    g.fillAll();
    g.setColour (accent); g.setFont (juce::FontOptions (26.f, juce::Font::bold));
    g.drawText ("ECHO LAB", 20, 8, 200, 36, juce::Justification::centredLeft);
    auto panelBox = [&] (juce::Rectangle<int> r, const char* title)
    {
        g.setColour (panel); g.fillRoundedRectangle (r.toFloat(), 10.f);
        g.setColour (dim); g.setFont (juce::FontOptions (11.f, juce::Font::bold));
        g.drawText (title, r.getX() + 12, r.getY() + 5, 200, 14, juce::Justification::centredLeft);
    };
    panelBox (pDelay, "DELAY"); panelBox (pTone, "TONE"); panelBox (pMotion, "MOTION");
    panelBox (pDuck, "DUCKING"); panelBox (pPitch, "PITCH AND GLITCH"); panelBox (pGate, "STEP GATE");
    panelBox (pTaps, "MULTI-TAP AND SPACE ECHO"); panelBox (pShift, "FREQUENCY SHIFT AND DUB"); panelBox (pThrow, "VOCAL THROW");
}

void EchoLabEditor::layoutKnobs (std::initializer_list<const char*> ids, juce::Rectangle<int> area)
{
    const int n = (int) ids.size(), w = area.getWidth() / juce::jmax (1, n);
    int i = 0;
    for (auto id : ids)
    {
        auto* k = find (id);
        auto col = area.withX (area.getX() + i * w).withWidth (w);
        k->name.setBounds (col.removeFromTop (16));
        k->value.setBounds (col.removeFromBottom (16));
        k->s.setBounds (col);
        ++i;
    }
}

void EchoLabEditor::resized()
{
    auto r = getLocalBounds().reduced (14);
    auto head = r.removeFromTop (44);
    save.setBounds (head.removeFromRight (60).reduced (0, 8)); head.removeFromRight (6);
    next.setBounds (head.removeFromRight (34).reduced (0, 8)); head.removeFromRight (6);
    presetBox.setBounds (head.removeFromRight (280).reduced (0, 8)); head.removeFromRight (6);
    prev.setBounds (head.removeFromRight (34).reduced (0, 8));
    r.removeFromTop (6);

    // row 1: delay + echo train
    auto row1 = r.removeFromTop (190);
    pDelay = row1.removeFromLeft (590);
    row1.removeFromLeft (10);
    pTrain = row1; train.setBounds (pTrain);
    {
        auto d = pDelay.reduced (10, 22);
        auto sel = d.removeFromTop (28);
        style.setBounds (sel.removeFromLeft (110)); sel.removeFromLeft (8);
        mode.setBounds (sel.removeFromLeft (110)); sel.removeFromLeft (8);
        pattern.setBounds (sel.removeFromLeft (110)); sel.removeFromLeft (8);
        sync.setBounds (sel.removeFromLeft (70)); sel.removeFromLeft (4);
        note.setBounds (sel.removeFromLeft (80));
        d.removeFromTop (4);
        layoutKnobs ({ "time", "feedback", "mix", "output" }, d.withTrimmedRight (0));
    }
    r.removeFromTop (10);

    // row 2: tone, motion, ducking
    auto row2 = r.removeFromTop (150);
    pTone = row2.removeFromLeft (370); row2.removeFromLeft (10);
    pMotion = row2.removeFromLeft (370); row2.removeFromLeft (10);
    pDuck = row2;
    layoutKnobs ({ "lowcut", "highcut", "drive", "age" }, pTone.reduced (8, 22));
    layoutKnobs ({ "moddepth", "modrate", "width", "ratio" }, pMotion.reduced (8, 22));
    {
        auto d = pDuck.reduced (8, 22);
        auto tog = d.removeFromBottom (28);
        layoutKnobs ({ "duck", "duckrel" }, d);
        freeze.setBounds (tog.removeFromLeft (100));
    }
    r.removeFromTop (10);

    // row 3: pitch and gate
    auto row3 = r.removeFromTop (202);
    r.removeFromTop (10);
    pPitch = row3.removeFromLeft (330); row3.removeFromLeft (10);
    pGate = row3;
    {
        auto d = pPitch.reduced (8, 22);
        auto tog = d.removeFromBottom (28);
        layoutKnobs ({ "pitch", "random", "glitch" }, d);
        reverse.setBounds (tog.removeFromLeft (100));
    }
    {
        auto d = pGate.reduced (10, 22);
        auto top = d.removeFromTop (28);
        gate.setBounds (top.removeFromLeft (70)); top.removeFromLeft (8);
        gateDiv.setBounds (top.removeFromLeft (80)); top.removeFromLeft (8);
        gateLen.setBounds (top.removeFromLeft (96)); top.removeFromLeft (8);
        gateTarget.setBounds (top.removeFromLeft (110));
        d.removeFromTop (6);
        auto stepRow = d.removeFromTop (34);
        const int sw = stepRow.getWidth() / 16;
        for (int i = 0; i < 16; ++i) steps[i].setBounds (stepRow.getX() + i * sw, stepRow.getY(), sw, stepRow.getHeight());
        d.removeFromTop (4);
        layoutKnobs ({ "gatedepth", "gateatk", "gaterel" }, d.withWidth (240));
    }

    // row 4: multi-tap / space echo, frequency shift / dub, vocal throw
    auto row4 = r;
    pTaps = row4.removeFromLeft (400); row4.removeFromLeft (10);
    pShift = row4.removeFromLeft (290); row4.removeFromLeft (10);
    pThrow = row4;
    {
        auto d = pTaps.reduced (8, 22);
        auto tog = d.removeFromBottom (28);
        layoutKnobs ({ "taps", "tapspread", "taptilt", "spaceverb" }, d);
        head1.setBounds (tog.removeFromLeft (90)); head2.setBounds (tog.removeFromLeft (90)); head3.setBounds (tog.removeFromLeft (90));
    }
    layoutKnobs ({ "shift", "dubfreq", "dubres" }, pShift.reduced (8, 22));
    {
        auto d = pThrow.reduced (8, 22);
        auto tog = d.removeFromBottom (28);
        layoutKnobs ({ "throwlen", "throwlevel", "throwfb" }, d);
        throwBtn.setBounds (tog.removeFromLeft (110).reduced (0, 1)); tog.removeFromLeft (8);
        throwOnly.setBounds (tog.removeFromLeft (120));
    }
}
