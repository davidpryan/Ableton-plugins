#include "PluginEditor.h"

static const juce::Colour bg1 (0xff101420), bg2 (0xff1e2540), accent (0xff7dd3fc), accent2 (0xfffbbf24);

void WkLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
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
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff343c60), cx, cy - ir, juce::Colour (0xff13172a), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -ir, 3.6f, ir * 0.45f, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (al)); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (accent.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

void WidthKitEditor::addKnob (Knob& k, const juce::String& id, const juce::String& title, const juce::String& tip)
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

WidthKitEditor::WidthKitEditor (WidthKitProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&laf);
    addKnob (amount, "amount", "AMOUNT", "How much of the Micro-Pitch or Haas effect is blended in.");
    addKnob (detune, "detune", "DETUNE", "Micro-Pitch only: the left channel goes up and the right goes down by this many cents. 5-12 cents is subtle; 20+ is a chorus.");
    addKnob (haas, "haas", "HAAS TIME", "Haas only: delay of one channel. Under about 30 ms the ear hears width, not an echo. Check Mono Check, because it combs in mono.");
    addKnob (mid, "mid", "MID GAIN", "Level of the centre (L+R) signal.");
    addKnob (side, "side", "SIDE GAIN", "Level of the sides (L-R). Raise for width, lower to focus the image.");
    addKnob (widthLo, "widthlo", "WIDTH LOW", "Stereo width below the low crossover. 0% is mono, 100% unchanged, 200% double.");
    addKnob (widthMid, "width", "WIDTH MID", "Stereo width between the two crossovers.");
    addKnob (widthHi, "widthhi", "WIDTH HIGH", "Stereo width above the high crossover. Wide highs open a mix without hurting the centre.");
    addKnob (xLo, "xlo", "LOW X-OVER", "Crossover between the low and mid imager bands.");
    addKnob (xHi, "xhi", "HIGH X-OVER", "Crossover between the mid and high imager bands.");
    addKnob (monoBelow, "monobelow", "MONO BELOW", "Everything below this frequency is summed to mono. Keeps bass solid on club systems and vinyl. Off at the minimum.");
    addKnob (output, "output", "OUTPUT", "Output level in dB.");

    addAndMakeVisible (widenerBox);
    widenerBox.addItemList (juce::StringArray { "Off", "Micro-Pitch", "Haas" }, 1);
    widenerBox.setTooltip ("Widener: Micro-Pitch detunes left and right in opposite directions; Haas delays one side by a few milliseconds.");
    widenerAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "widener", widenerBox);
    addAndMakeVisible (haasSideBox);
    haasSideBox.addItemList (juce::StringArray { "Delay left", "Delay right" }, 1);
    haasSideBox.setTooltip ("Which channel the Haas delay is applied to. It pulls the image toward the other side.");
    haasSideAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "haasside", haasSideBox);
    addAndMakeVisible (monoBtn);
    monoBtn.setTooltip ("Sum the output to mono to check for phase problems and level drops.");
    monoAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "mono", monoBtn);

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

void WidthKitEditor::timerCallback()
{
    const int w = (int) proc.apvts.getRawParameterValue ("widener")->load();
    if (w != lastWidener)
    {   // grey out the knobs the current widener doesn't use
        lastWidener = w;
        amount.s.setEnabled (w != 0);
        detune.s.setEnabled (w == 1);
        haas.s.setEnabled (w == 2); haasSideBox.setEnabled (w == 2);
        repaint();
    }
    repaint (scopeArea.expanded (60, 20));
}

void WidthKitEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = widthkit::getFactoryPresets();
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

void WidthKitEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void WidthKitEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    const float s = getWidth() / 720.f;
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("WIDTH KIT", (int) (20 * s), (int) (10 * s), (int) (160 * s), (int) (30 * s), juce::Justification::left);

    // goniometer (mid up, side across, rotated 45 degrees like a classic vectorscope) + correlation bar + L/R meters
    auto r = scopeArea.toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (r, 6.f);
    const float side = juce::jmin (r.getHeight() - 8.f, r.getWidth() * 0.45f);
    juce::Rectangle<float> gon (r.getX() + 8.f, r.getCentreY() - side * 0.5f, side, side);
    const float cx = gon.getCentreX(), cy = gon.getCentreY(), k = side * 0.5f * 1.6f;
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawLine (gon.getX(), cy, gon.getRight(), cy, 1.f); g.drawLine (cx, gon.getY(), cx, gon.getBottom(), 1.f);
    g.drawEllipse (gon.reduced (1.f), 1.f);
    g.setColour (juce::Colours::white.withAlpha (0.4f)); g.setFont (juce::FontOptions (10.f * s));
    g.drawText ("M", (int) cx - 6, (int) gon.getY(), 12, 12, juce::Justification::centred);
    g.drawText ("S", (int) gon.getRight() - 12, (int) cy - 6, 12, 12, juce::Justification::centred);
    const int wr = proc.scopeWrite.load (std::memory_order_acquire);
    for (int i = 0; i < WidthKitProcessor::kScopePoints; ++i)
    {
        const int idx = (wr + i) % WidthKitProcessor::kScopePoints;
        const float m = proc.scopeM[(size_t) idx].load (std::memory_order_relaxed), sd = proc.scopeS[(size_t) idx].load (std::memory_order_relaxed);
        const float age = (float) i / (float) WidthKitProcessor::kScopePoints;
        const float px = juce::jlimit (gon.getX(), gon.getRight(), cx + sd * k * 2.f), py = juce::jlimit (gon.getY(), gon.getBottom(), cy - m * k * 2.f);
        g.setColour (accent.withAlpha (0.1f + 0.7f * age * age)); g.fillEllipse (px - 1.5f, py - 1.5f, 3.f, 3.f);
    }

    // correlation bar: -1 .. +1
    juce::Rectangle<float> cb (gon.getRight() + 24.f * s, r.getCentreY() - 28.f * s, r.getRight() - gon.getRight() - 48.f * s, 12.f * s);
    g.setColour (juce::Colours::white.withAlpha (0.7f)); g.setFont (juce::FontOptions (12.f * s, juce::Font::bold));
    g.drawText ("CORRELATION", cb.getX(), cb.getY() - 18.f * s, cb.getWidth(), 16.f * s, juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (0.1f)); g.fillRoundedRectangle (cb, 4.f);
    const float corr = proc.correlation.load();
    const float zx = cb.getX() + cb.getWidth() * 0.5f, vx = cb.getX() + cb.getWidth() * (corr * 0.5f + 0.5f);
    g.setColour (corr < 0.f ? juce::Colour (0xffef4444) : (corr < 0.3f ? accent2 : accent));
    g.fillRoundedRectangle (juce::Rectangle<float> (juce::jmin (zx, vx), cb.getY(), std::abs (vx - zx), cb.getHeight()), 3.f);
    g.setColour (juce::Colours::white.withAlpha (0.5f)); g.drawLine (zx, cb.getY() - 3.f, zx, cb.getBottom() + 3.f, 1.f);
    g.setFont (juce::FontOptions (10.f * s));
    g.drawText ("-1", cb.getX(), cb.getBottom() + 3.f, 30, 12, juce::Justification::left);
    g.drawText ("0", zx - 15, cb.getBottom() + 3.f, 30, 12, juce::Justification::centred);
    g.drawText ("+1", cb.getRight() - 30, cb.getBottom() + 3.f, 30, 12, juce::Justification::right);
    g.setFont (juce::FontOptions (11.f * s));
    g.drawText (corr < 0.f ? "Out of phase: will cancel in mono" : (corr < 0.3f ? "Very wide: check in mono" : "Mono compatible"),
                cb.getX(), cb.getBottom() + 18.f * s, cb.getWidth(), 14.f * s, juce::Justification::centredLeft);

    // L / R peak meters (right edge)
    auto meter = [&] (float x, float v)
    {
        juce::Rectangle<float> rc (x, 60.f * s, 7.f * s, 300.f * s);
        g.setColour (juce::Colours::white.withAlpha (0.08f)); g.fillRoundedRectangle (rc, 3.f);
        const float h = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (v, -60.f) + 60.f) / 60.f) * rc.getHeight();
        g.setColour (accent); g.fillRoundedRectangle (rc.withTop (rc.getBottom() - h), 3.f);
    };
    meter ((float) getWidth() - 28.f * s, proc.outLevelL.load()); meter ((float) getWidth() - 18.f * s, proc.outLevelR.load());
}

void WidthKitEditor::resized()
{
    const float s = getWidth() / 720.f;
    auto top = getLocalBounds().removeFromTop ((int) (48 * s)).reduced ((int) (12 * s), (int) (8 * s));
    save.setBounds (top.removeFromRight ((int) (60 * s))); top.removeFromRight (4);
    next.setBounds (top.removeFromRight ((int) (30 * s))); prev.setBounds (top.removeFromRight ((int) (30 * s)));
    presetBox.setBounds (top.removeFromRight ((int) (210 * s)).reduced (4, 0));
    top.removeFromLeft ((int) (150 * s));
    widenerBox.setBounds (top.removeFromLeft ((int) (150 * s)).reduced (4, 0));

    auto area = getLocalBounds().withTrimmedTop ((int) (56 * s)).withTrimmedBottom ((int) (28 * s)).withTrimmedRight ((int) (36 * s)).reduced ((int) (14 * s));
    scopeArea = area.removeFromTop ((int) (area.getHeight() * 0.26f)).reduced (0, (int) (4 * s));
    const int rowH = area.getHeight() / 3;
    auto row1 = area.removeFromTop (rowH), row2 = area.removeFromTop (rowH), row3 = area;
    auto place = [&] (Knob& k, juce::Rectangle<int> r)
    {
        k.name.setBounds (r.removeFromTop ((int) (18 * s))); k.value.setBounds (r.removeFromBottom ((int) (18 * s))); k.s.setBounds (r);
        k.name.setFont (juce::FontOptions (12.f * s, juce::Font::bold)); k.value.setFont (juce::FontOptions (12.f * s));
    };
    Knob* a[] = { &amount, &detune, &haas, &mid, &side };
    Knob* b[] = { &widthLo, &widthMid, &widthHi, &xLo, &xHi };
    const int cw = row1.getWidth() / 5;
    for (auto* k : a) place (*k, row1.removeFromLeft (cw));
    for (auto* k : b) place (*k, row2.removeFromLeft (cw));
    place (monoBelow, row3.removeFromLeft (cw)); place (output, row3.removeFromLeft (cw));
    row3.removeFromLeft (cw / 4);
    auto col = row3.reduced (0, (int) (14 * s));
    haasSideBox.setBounds (col.removeFromTop (col.getHeight() / 2).reduced (6, 4));
    monoBtn.setBounds (col.reduced (6, 4));
    help.setBounds (getLocalBounds().removeFromBottom ((int) (26 * s)));
}
