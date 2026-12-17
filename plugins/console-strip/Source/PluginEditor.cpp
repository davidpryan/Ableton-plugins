#include "PluginEditor.h"

namespace
{
const juce::Colour bg1 (0xff15181d), bg2 (0xff262b33), panel (0xff1d2128), ink (0xffe8e2d4);
const juce::Colour cGate (0xff7fb3a6), cHp (0xffb0b0b0), cLf (0xff6b8fd6), cLmf (0xff5bb36a), cHmf (0xff4fa3c7), cHf (0xffd65b5b);
const juce::Colour cPul (0xffd9a441), cComp (0xffe07a3f), cOut (0xffc9c3b6);
constexpr int kBaseW = 1120, kBaseH = 600;
}

CsLookAndFeel::CsLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2c323b));
    setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.12f));
    setColour (juce::ComboBox::textColourId, ink);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff20252c));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, cPul.withAlpha (0.5f));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2c323b));
    setColour (juce::TextButton::textColourOffId, ink);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff101215));
    setColour (juce::TooltipWindow::textColourId, ink);
}

void CsLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
{
    auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
    const float ang = a0 + pos * (a1 - a0), th = juce::jmax (2.5f, r * 0.11f);
    const auto col = s.findColour (juce::Slider::rotarySliderFillColourId);
    const float al = s.isEnabled() ? 1.f : 0.35f;

    // scale ticks, like a console's printed legend
    g.setColour (juce::Colours::white.withAlpha (0.18f * al));
    const int ticks = s.getInterval() >= 1.0 && s.getMaximum() - s.getMinimum() <= 8.0 ? (int) (s.getMaximum() - s.getMinimum()) + 1 : 11;
    for (int i = 0; i < ticks; ++i)
    {
        const float a = a0 + (a1 - a0) * (float) i / (float) (ticks - 1);
        const float r1 = r - 1.f, r0 = r - th * 0.9f;
        g.drawLine (cx + r0 * std::sin (a), cy - r0 * std::cos (a), cx + r1 * std::sin (a), cy - r1 * std::cos (a), 1.f);
    }
    // value arc from zero (bipolar knobs) or from the start
    const float zero = s.getMinimum() < 0 && s.getMaximum() > 0 ? (float) s.valueToProportionOfLength (0.0) : 0.f;
    juce::Path val; val.addCentredArc (cx, cy, r - th * 1.6f, r - th * 1.6f, 0, a0 + zero * (a1 - a0), ang, true);
    g.setColour (col.withAlpha (0.9f * al));
    g.strokePath (val, juce::PathStrokeType (th * 0.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    // cap
    const float ir = r - th * 2.6f;
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a505a), cx, cy - ir, juce::Colour (0xff1a1d22), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    g.setColour (col.withAlpha (0.55f * al)); g.drawEllipse (cx - ir, cy - ir, ir * 2, ir * 2, 1.2f);
    juce::Path p; p.addRoundedRectangle (-1.5f, -ir, 3.f, ir * 0.55f, 1.2f);
    g.setColour (ink.withAlpha (al)); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (col.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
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
    g.setFont (juce::FontOptions (juce::jmin (13.f, r.getHeight() * 0.6f), juce::Font::bold));
    g.drawText (b.getButtonText(), r.withTrimmedLeft (d + 10.f), juce::Justification::centredLeft);
}

// ------------------------------------------------------------------------------------------------
ConsoleStripEditor::Knob& ConsoleStripEditor::knob (const char* id, const juce::String& title, const juce::String& tip, juce::Colour c)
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

ConsoleStripEditor::Toggle& ConsoleStripEditor::toggle (const char* id, const juce::String& text, const juce::String& tip)
{
    toggles.push_back (std::make_unique<Toggle>());
    auto& t = *toggles.back();
    t.b.setButtonText (text); t.b.setTooltip (tip);
    t.att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, t.b);
    addAndMakeVisible (t.b);
    return t;
}

ConsoleStripEditor::Combo& ConsoleStripEditor::combo (const char* id, const juce::String& tip)
{
    combos.push_back (std::make_unique<Combo>());
    auto& c = *combos.back();
    if (auto* ch = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.c.addItemList (ch->choices, 1);
    c.c.setTooltip (tip);
    c.att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.c);
    addAndMakeVisible (c.c);
    return c;
}

ConsoleStripEditor::ConsoleStripEditor (ConsoleStripProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    auto cell = [] (Section& s, Knob& k, int col, int row) { s.cells.push_back ({ &k, nullptr, col, row }); };
    auto ccell = [] (Section& s, juce::Component& c, int col, int row) { s.cells.push_back ({ nullptr, &c, col, row }); };

    // GATE
    {
        Section s; s.title = "GATE"; s.colour = cGate; s.cols = 2;
        s.on = &toggle ("gateon", "GATE", "Switch the gate / expander in.");
        s.type = &combo ("gatemode", "Gate closes fully to Range below the threshold; Expander turns quiet parts down gently (1:2).");
        cell (s, knob ("gatethr", "THRESH", "Level the key signal must pass to open the gate.", cGate), 0, 0);
        cell (s, knob ("gaterange", "RANGE", "How far the gate turns down when closed. -80 dB is silence; -10 dB just ducks spill.", cGate), 1, 0);
        cell (s, knob ("gateatk", "ATTACK", "How fast the gate opens. Very short times can click on low notes.", cGate), 0, 1);
        cell (s, knob ("gatehold", "HOLD", "How long the gate stays open after the signal drops below the threshold.", cGate), 1, 1);
        cell (s, knob ("gaterel", "RELEASE", "How fast the gate closes after Hold.", cGate), 0, 2);
        cell (s, knob ("gatekey", "KEY HPF", "High-pass the gate's detector so kick spill or rumble does not open it.", cGate), 1, 2);
        sections.push_back (std::move (s));
    }
    // BRITISH EQ
    {
        Section s; s.title = "BRITISH EQ"; s.colour = cLmf; s.cols = 5;
        s.on = &toggle ("eqon", "EQ", "Switch the four-band console EQ and filters in.");
        s.type = &combo ("eqtype", "Brown: constant-Q bands and gentle shelves. Black: bands narrow as you boost or cut further, shelves have a small overshoot.");
        cell (s, knob ("hpf", "HPF", "18 dB/oct high-pass. Fully left is off.", cHp), 0, 0);
        cell (s, knob ("lpf", "LPF", "12 dB/oct low-pass. Fully right is off.", cHp), 0, 1);
        cell (s, knob ("lfgain", "LF", "Low band gain.", cLf), 1, 0);
        cell (s, knob ("lffreq", "LF FREQ", "Low band frequency.", cLf), 1, 1);
        auto& lfb = toggle ("lfbell", "BELL", "Low band as a bell instead of a shelf.");
        lfb.b.setColour (juce::ToggleButton::tickColourId, cLf); ccell (s, lfb.b, 1, 2);
        cell (s, knob ("lmfgain", "LMF", "Low-mid band gain.", cLmf), 2, 0);
        cell (s, knob ("lmffreq", "LMF FREQ", "Low-mid band frequency.", cLmf), 2, 1);
        cell (s, knob ("lmfq", "LMF Q", "Low-mid bandwidth. Higher is narrower.", cLmf), 2, 2);
        cell (s, knob ("hmfgain", "HMF", "High-mid band gain.", cHmf), 3, 0);
        cell (s, knob ("hmffreq", "HMF FREQ", "High-mid band frequency.", cHmf), 3, 1);
        cell (s, knob ("hmfq", "HMF Q", "High-mid bandwidth. Higher is narrower.", cHmf), 3, 2);
        cell (s, knob ("hfgain", "HF", "High band gain.", cHf), 4, 0);
        cell (s, knob ("hffreq", "HF FREQ", "High band frequency.", cHf), 4, 1);
        auto& hfb = toggle ("hfbell", "BELL", "High band as a bell instead of a shelf.");
        hfb.b.setColour (juce::ToggleButton::tickColourId, cHf); ccell (s, hfb.b, 4, 2);
        sections.push_back (std::move (s));
    }
    // PASSIVE (Pultec-style) EQ
    {
        Section s; s.title = "PASSIVE EQ"; s.colour = cPul; s.cols = 3;
        s.on = &toggle ("pulon", "PASSIVE", "Switch the passive program EQ (and its tube make-up stage) in.");
        cell (s, knob ("pullowfreq", "LOW FREQ", "Low frequency for both boost and attenuation.", cPul), 0, 0);
        cell (s, knob ("pullowboost", "BOOST", "Low shelf boost. Add some Atten too for the classic trick: a fat low end with a dip just above it.", cPul), 0, 1);
        cell (s, knob ("pullowatten", "ATTEN", "Low attenuation. Turns over higher and more gently than the boost.", cPul), 0, 2);
        cell (s, knob ("pulhighfreq", "HIGH FREQ", "Frequency of the high boost.", cPul), 1, 0);
        cell (s, knob ("pulhighboost", "BOOST", "High peak boost.", cPul), 1, 1);
        cell (s, knob ("pulhighbw", "BANDWIDTH", "Width of the high boost: left is sharp, right is broad.", cPul), 1, 2);
        cell (s, knob ("pulattensel", "ATTEN SEL", "Frequency of the high attenuation shelf.", cPul), 2, 0);
        cell (s, knob ("pulhighatten", "ATTEN", "High shelf cut. Pair with a high boost to add air without harshness.", cPul), 2, 1);
        sections.push_back (std::move (s));
    }
    // COMPRESSOR
    {
        Section s; s.title = "COMPRESSOR"; s.colour = cComp; s.cols = 3;
        s.on = &toggle ("compon", "COMP", "Switch the compressor in.");
        s.type = &combo ("comptype", "VCA: clean bus glue. FET: very fast and gritty when pushed. Opto: smooth, program-dependent, great on vocals and bass.");
        cell (s, knob ("compthr", "THRESH", "Level above which compression starts.", cComp), 0, 0);
        cell (s, knob ("compratio", "RATIO", "How hard the compressor works above the threshold. 20:1 is limiting.", cComp), 1, 0);
        cell (s, knob ("compmakeup", "MAKEUP", "Gain after compression.", cComp), 2, 0);
        cell (s, knob ("compatk", "ATTACK", "How fast it clamps down. Slower lets transients punch through. (FET caps at 5 ms, Opto starts at 4 ms.)", cComp), 0, 1);
        cell (s, knob ("comprel", "RELEASE", "How fast it lets go. In Opto this sets the slow second stage.", cComp), 1, 1);
        cell (s, knob ("compmix", "MIX", "Parallel compression: blend the dry signal back in.", cComp), 2, 1);
        cell (s, knob ("compschp", "SC HPF", "High-pass the detector so the low end does not pump the whole signal.", cComp), 0, 2);
        auto& ar = toggle ("compauto", "AUTO", "VCA auto release: quick recovery after transients, slower after sustained compression.");
        ar.b.setColour (juce::ToggleButton::tickColourId, cComp); ccell (s, ar.b, 1, 2);
        sections.push_back (std::move (s));
    }
    // DRIVE + OUTPUT
    {
        Section s; s.title = "DRIVE / OUT"; s.colour = cOut; s.cols = 2;
        s.on = &toggle ("driveon", "DRIVE", "Switch the 4x oversampled drive stage in.");
        cell (s, knob ("input", "INPUT", "Input trim. Hits the gate, compressor and drive harder.", cOut), 0, 0);
        cell (s, knob ("output", "OUTPUT", "Output level.", cOut), 1, 0);
        cell (s, knob ("drive", "DRIVE", "Saturation amount, level-matched so you hear density rather than volume.", cOut), 0, 1);
        ccell (s, combo ("drivetype", "Console: transformer, lows saturate first. Tube: warm even harmonics. Tape: soft top end.").c, 0, 2);
        s.cells.back().span = 2;
        ccell (s, combo ("drivepos", "Drive before the gate (into the channel) or after the compressor (at the output).").c, 1, 1);
        sections.push_back (std::move (s));
    }
    for (auto& s : sections) if (s.on) s.on->b.setColour (juce::ToggleButton::tickColourId, s.colour);

    orderBox = &combo ("order", "Put the EQs before the compressor (the compressor hears the EQ) or after it (the EQ shapes the compressed sound).");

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
    help.setText ("Hover a control for help. Double-click a knob to reset it. The curve shows both EQs together.", juce::dontSendNotification);
    addAndMakeVisible (help);

    setResizable (true, true);
    setResizeLimits (840, 450, 1960, 1050);
    getConstrainer()->setFixedAspectRatio ((double) kBaseW / kBaseH);
    setSize (kBaseW, kBaseH);
    startTimerHz (30);
}

ConsoleStripEditor::~ConsoleStripEditor() { setLookAndFeel (nullptr); }

void ConsoleStripEditor::timerCallback()
{
    auto ballistics = [] (float& m, float v) { m = v > m ? v : m * 0.85f + v * 0.15f; };
    ballistics (mIn, proc.inLevel.load()); ballistics (mOut, proc.outLevel.load());
    ballistics (mGate, -proc.gateGr.load()); ballistics (mComp, proc.compGr.load());
    if (! presetBox.isPopupActive() && presetBox.getText() != proc.currentPresetName)
        presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
    repaint (curveArea.getUnion (transferArea).getUnion (meterArea).expanded (4));
    for (auto& s : sections)
    {   // dim a switched-off section
        const bool on = s.on == nullptr || s.on->b.getToggleState();
        for (auto& c : s.cells)
        {
            if (c.knob != nullptr) c.knob->s.setAlpha (on ? 1.f : 0.55f);
            else if (c.comp != nullptr) c.comp->setAlpha (on ? 1.f : 0.55f);
        }
    }
}

void ConsoleStripEditor::refreshPresetMenu()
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

void ConsoleStripEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void ConsoleStripEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    const float s = (float) getWidth() / kBaseW;
    g.setColour (ink); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("CONSOLE STRIP", juce::roundToInt (18 * s), juce::roundToInt (10 * s), juce::roundToInt (220 * s), juce::roundToInt (28 * s), juce::Justification::left);
    g.setColour (ink.withAlpha (0.45f)); g.setFont (juce::FontOptions (11.f * s));
    g.drawText ("ORDER", juce::roundToInt (250 * s), juce::roundToInt (10 * s), juce::roundToInt (50 * s), juce::roundToInt (28 * s), juce::Justification::centredRight);

    // section panels
    for (auto& sec : sections)
    {
        auto r = sec.bounds.toFloat();
        g.setColour (panel); g.fillRoundedRectangle (r, 6.f * s);
        g.setColour (sec.colour.withAlpha (0.8f)); g.fillRoundedRectangle (r.withHeight (3.f * s), 1.5f);
        g.setColour (ink.withAlpha (0.85f)); g.setFont (juce::FontOptions (12.f * s, juce::Font::bold));
        if (sec.on == nullptr)
            g.drawText (sec.title, r.withHeight (28.f * s).reduced (8.f * s, 0), juce::Justification::centredLeft);
    }

    const auto p = proc.readParams();
    const double fs = proc.getRate() > 0 ? proc.getRate() : 48000.0;

    // EQ curve
    {
        auto r = curveArea.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r, 6.f * s);
        auto in = r.reduced (8.f * s, 6.f * s);
        auto xOf = [&] (double f) { return in.getX() + (float) (std::log (f / 20.0) / std::log (1000.0)) * in.getWidth(); };
        auto yOf = [&] (double db) { return in.getCentreY() - (float) (db / 18.0) * in.getHeight() * 0.5f; };
        g.setFont (juce::FontOptions (10.f * s));
        for (double f : { 50.0, 100.0, 200.0, 500.0, 1000.0, 2000.0, 5000.0, 10000.0 })
        {
            g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawVerticalLine ((int) xOf (f), in.getY(), in.getBottom());
            g.setColour (ink.withAlpha (0.3f));
            g.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f), (int) xOf (f) + 2, (int) in.getBottom() - (int) (12 * s), 30, (int) (12 * s), juce::Justification::left);
        }
        for (double db : { -12.0, -6.0, 0.0, 6.0, 12.0 })
        {
            g.setColour (juce::Colours::white.withAlpha (db == 0 ? 0.14f : 0.05f)); g.drawHorizontalLine ((int) yOf (db), in.getX(), in.getRight());
        }
        cs::EqCoefs e; cs::designEq (p, fs, e);
        juce::Path path, fill;
        const int N = 240;
        for (int i = 0; i <= N; ++i)
        {
            const double f = 20.0 * std::pow (1000.0, (double) i / N);
            const float x = in.getX() + in.getWidth() * (float) i / N;
            const float y = juce::jlimit (in.getY(), in.getBottom(), yOf (f < fs * 0.5 ? cs::eqResponseDb (e, p, fs, f) : -60.0));
            if (i == 0) { path.startNewSubPath (x, y); fill.startNewSubPath (x, yOf (0)); fill.lineTo (x, y); }
            else { path.lineTo (x, y); fill.lineTo (x, y); }
        }
        fill.lineTo (in.getRight(), yOf (0)); fill.closeSubPath();
        g.setColour (cPul.withAlpha (0.14f)); g.fillPath (fill);
        g.setColour ((p.eqOn || p.pulOn) ? cPul : ink.withAlpha (0.3f)); g.strokePath (path, juce::PathStrokeType (2.f * s));
        g.setColour (ink.withAlpha (0.4f)); g.setFont (juce::FontOptions (10.f * s, juce::Font::bold));
        g.drawText ("EQ", in.toNearestInt().reduced (4), juce::Justification::topLeft);
    }

    // compressor transfer curve
    {
        auto r = transferArea.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r, 6.f * s);
        auto in = r.reduced (8.f * s);
        auto xy = [&] (float db) { return in.getX() + (db + 60.f) / 60.f * in.getWidth(); };
        auto yy = [&] (float db) { return in.getBottom() - (db + 60.f) / 60.f * in.getHeight(); };
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.drawLine (in.getX(), in.getBottom(), in.getRight(), in.getY());
        const float knee = p.compType == 1 ? 2.f : p.compType == 2 ? 12.f : 4.f;
        juce::Path c;
        for (int i = 0; i <= 60; ++i)
        {
            const float x = -60.f + (float) i;
            const float y = x - cs::Compressor::staticGr (x, p.compThr, p.compRatio, knee) + p.compMakeup;
            if (i == 0) c.startNewSubPath (xy (x), juce::jlimit (in.getY(), in.getBottom(), yy (y)));
            else c.lineTo (xy (x), juce::jlimit (in.getY(), in.getBottom(), yy (y)));
        }
        g.setColour (p.compOn ? cComp : ink.withAlpha (0.3f)); g.strokePath (c, juce::PathStrokeType (2.f * s));
        g.setColour (cComp.withAlpha (0.35f)); g.drawVerticalLine ((int) xy (p.compThr), in.getY(), in.getBottom());
        g.setColour (ink.withAlpha (0.4f)); g.setFont (juce::FontOptions (10.f * s, juce::Font::bold));
        g.drawText ("COMP", in.toNearestInt().reduced (2), juce::Justification::topLeft);
    }

    // meters: IN, GATE (reduction), COMP (reduction), OUT
    {
        auto r = meterArea.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r, 6.f * s);
        auto in = r.reduced (8.f * s, 6.f * s);
        const float lab = 14.f * s;
        const float w = in.getWidth() / 4.f;
        struct M { const char* name; float frac; juce::Colour c; bool fromTop; };
        auto lvl = [] (float v) { return juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (v, -60.f) + 60.f) / 60.f); };
        const M ms[] = { { "IN", lvl (mIn), cOut, false }, { "GATE", juce::jlimit (0.f, 1.f, mGate / 40.f), cGate, true },
                         { "COMP", juce::jlimit (0.f, 1.f, mComp / 24.f), cComp, true }, { "OUT", lvl (mOut), cOut, false } };
        for (int i = 0; i < 4; ++i)
        {
            auto col = juce::Rectangle<float> (in.getX() + w * (float) i, in.getY(), w, in.getHeight());
            auto bar = col.withTrimmedBottom (lab).reduced (w * 0.28f, 0);
            g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (bar, 2.f);
            const float h = ms[i].frac * bar.getHeight();
            g.setColour (ms[i].c.withAlpha (0.9f));
            g.fillRoundedRectangle (ms[i].fromTop ? bar.withHeight (h) : bar.withTop (bar.getBottom() - h), 2.f);
            g.setColour (ink.withAlpha (0.5f)); g.setFont (juce::FontOptions (9.f * s, juce::Font::bold));
            g.drawText (ms[i].name, col.withTop (col.getBottom() - lab), juce::Justification::centred);
        }
    }
}

void ConsoleStripEditor::resized()
{
    const float s = (float) getWidth() / kBaseW;
    auto S = [s] (float v) { return juce::roundToInt (v * s); };

    auto top = getLocalBounds().removeFromTop (S (48)).reduced (S (12), S (9));
    save.setBounds (top.removeFromRight (S (60))); top.removeFromRight (S (4));
    next.setBounds (top.removeFromRight (S (30))); prev.setBounds (top.removeFromRight (S (30)));
    presetBox.setBounds (top.removeFromRight (S (230)).reduced (S (4), 0));
    top.removeFromLeft (S (296));
    orderBox->c.setBounds (top.removeFromLeft (S (180)));

    auto area = getLocalBounds().withTrimmedTop (S (50)).withTrimmedBottom (S (26)).reduced (S (12), 0);
    auto disp = area.removeFromTop (S (160));
    meterArea = disp.removeFromRight (S (150));
    disp.removeFromRight (S (8));
    transferArea = disp.removeFromRight (S (160));
    disp.removeFromRight (S (8));
    curveArea = disp;
    area.removeFromTop (S (10));

    int totalCols = 0; for (auto& sec : sections) totalCols += sec.cols;
    const int gap = S (8);
    const float colW = (float) (area.getWidth() - gap * ((int) sections.size() - 1)) / (float) totalCols;
    float x = (float) area.getX();
    for (auto& sec : sections)
    {
        const int w = juce::roundToInt (colW * (float) sec.cols);
        sec.bounds = juce::Rectangle<int> (juce::roundToInt (x), area.getY(), w, area.getHeight());
        x += (float) w + (float) gap;

        auto inner = sec.bounds.reduced (S (4), S (4));
        auto head = inner.removeFromTop (S (26)).withTrimmedTop (S (2));
        if (sec.on != nullptr) sec.on->b.setBounds (head.removeFromLeft (juce::jmin (S (86), head.getWidth() * 9 / 20)));
        if (sec.type != nullptr) sec.type->c.setBounds (head.reduced (S (4), S (1)));
        inner.removeFromTop (S (4));

        const float cw = (float) inner.getWidth() / (float) sec.cols, rh = (float) inner.getHeight() / 3.f;
        for (auto& c : sec.cells)
        {
            auto r = juce::Rectangle<float> ((float) inner.getX() + cw * (float) c.col, (float) inner.getY() + rh * (float) c.row, cw * (float) c.span, rh).toNearestInt();
            if (c.knob != nullptr)
            {
                auto& k = *c.knob;
                k.name.setBounds (r.removeFromTop (S (15)));
                k.value.setBounds (r.removeFromBottom (S (15)));
                k.s.setBounds (r);
                k.name.setFont (juce::FontOptions (10.5f * s, juce::Font::bold));
                k.value.setFont (juce::FontOptions (10.5f * s));
            }
            else if (c.comp != nullptr)
            {
                c.comp->setBounds (r.withSizeKeepingCentre (r.getWidth() - S (c.span > 1 ? 24 : 6), juce::jmin (r.getHeight(), S (26))));
            }
        }
    }
    help.setBounds (getLocalBounds().removeFromBottom (S (24)));
}
