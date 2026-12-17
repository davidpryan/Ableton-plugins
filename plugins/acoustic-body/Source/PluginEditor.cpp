#include "PluginEditor.h"

static const juce::Colour bg1 (0xff15110e), bg2 (0xff2a211a), accent (0xfff4b860), accent2 (0xff7fd1c7), panelCol (0x30000000);

AbLookAndFeel::AbLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff3a2e24));
    setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.15f));
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff2b221b));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff3a2e24));
}

void AbLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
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
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff4a3b2e), cx, cy - ir, juce::Colour (0xff1c1611), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.8f, -ir, 3.6f, ir * 0.45f, 1.5f);
    g.setColour (juce::Colours::white.withAlpha (al)); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    if (s.hasKeyboardFocus (false)) { g.setColour (accent.withAlpha (0.5f)); g.drawEllipse (cx - r, cy - r, r * 2, r * 2, 1.f); }
}

// ================================================================ mic pad
MicPad::MicPad (AcousticBodyProcessor& p) : proc (p)
{
    pos[0] = proc.apvts.getParameter ("mic1Pos"); dist[0] = proc.apvts.getParameter ("mic1Dist");
    pos[1] = proc.apvts.getParameter ("mic2Pos"); dist[1] = proc.apvts.getParameter ("mic2Dist");
    setTooltip ("Drag a mic sideways to move it along the guitar, up or down to change its distance. Double-click a mic to reset it.");
}

juce::Rectangle<float> MicPad::guitarArea() const
{
    auto r = getLocalBounds().toFloat().reduced (10.f, 8.f);
    r.removeFromBottom (14.f);                       // landmark labels
    return r.removeFromBottom (r.getHeight() * 0.56f);
}
float MicPad::posToX (float p) const { auto g = guitarArea(); const float x0 = g.getX() + g.getWidth() * 0.13f, x1 = g.getRight() - 4.f; return x0 + p * (x1 - x0); }
float MicPad::xToPos (float x) const { auto g = guitarArea(); const float x0 = g.getX() + g.getWidth() * 0.13f, x1 = g.getRight() - 4.f; return juce::jlimit (0.f, 1.f, (x - x0) / (x1 - x0)); }
float MicPad::distToY (float cm) const
{
    auto g = guitarArea();
    const float yNear = g.getY() + 2.f, yFar = 26.f;
    return yNear + dist[0]->convertTo0to1 (cm) * (yFar - yNear);
}
float MicPad::yToDist (float y) const
{
    auto g = guitarArea();
    const float yNear = g.getY() + 2.f, yFar = 26.f;
    return dist[0]->convertFrom0to1 (juce::jlimit (0.f, 1.f, (y - yNear) / (yFar - yNear)));
}
bool MicPad::micVisible (int m) const { return m == 0 || proc.apvts.getRawParameterValue ("setup")->load() > 0.5f; }
juce::Point<float> MicPad::micPoint (int m) const
{
    return { posToX (pos[m]->convertFrom0to1 (pos[m]->getValue())), distToY (dist[m]->convertFrom0to1 (dist[m]->getValue())) };
}

void MicPad::setMic (int m, juce::Point<float> pt)
{
    pos[m]->setValueNotifyingHost (pos[m]->convertTo0to1 (xToPos (pt.x)));
    dist[m]->setValueNotifyingHost (dist[m]->convertTo0to1 (yToDist (pt.y)));
    repaint();
}

void MicPad::mouseDown (const juce::MouseEvent& e)
{
    dragging = -1; float best = 1e9f;
    for (int m = 1; m >= 0; --m)   // mic 2 is drawn on top, so it wins ties
        if (micVisible (m))
        {
            const float d = micPoint (m).getDistanceFrom (e.position);
            if (d < best) { best = d; dragging = m; }
        }
    if (dragging < 0) return;
    if (best > 26.f && ! micVisible (1)) best = 0;   // single mic: click anywhere to move it
    if (best > 26.f) { dragging = -1; return; }
    pos[dragging]->beginChangeGesture(); dist[dragging]->beginChangeGesture();
    setMic (dragging, e.position);
}
void MicPad::mouseDrag (const juce::MouseEvent& e) { if (dragging >= 0) setMic (dragging, e.position); }
void MicPad::mouseUp (const juce::MouseEvent&)
{
    if (dragging >= 0) { pos[dragging]->endChangeGesture(); dist[dragging]->endChangeGesture(); }
    dragging = -1;
}
void MicPad::mouseDoubleClick (const juce::MouseEvent& e)
{
    for (int m = 0; m < 2; ++m)
        if (micVisible (m) && micPoint (m).getDistanceFrom (e.position) < 26.f)
        {
            for (auto* q : { pos[m], dist[m] }) { q->beginChangeGesture(); q->setValueNotifyingHost (q->getDefaultValue()); q->endChangeGesture(); }
            repaint(); return;
        }
}

void MicPad::paintGuitar (juce::Graphics& g, juce::Rectangle<float> a)
{
    const int bodyType = juce::roundToInt (proc.apvts.getRawParameterValue ("body")->load());
    static const float scale[acousticbody::NumBodies] = { 1.0f, 1.08f, 0.94f, 0.8f, 0.92f, 1.0f, 0.98f };
    const float sc = scale[juce::jlimit (0, acousticbody::NumBodies - 1, bodyType)] * (1.f + 0.08f * proc.apvts.getRawParameterValue ("size")->load());
    const float cy = a.getCentreY(), u = posToX (1.f) - posToX (0.f);
    const float hu = a.getHeight() * 0.37f * sc, hl = a.getHeight() * 0.49f * sc;

    // neck and headstock direction (to the left)
    auto neck = juce::Rectangle<float> (a.getX(), cy - a.getHeight() * 0.08f, posToX (0.34f) - a.getX(), a.getHeight() * 0.16f);
    g.setColour (juce::Colour (0xff5a3a22)); g.fillRect (neck);
    g.setColour (juce::Colour (0xffd8c7a5).withAlpha (0.55f));
    for (float fp = posToX (0.f) - u * 0.6f; fp < posToX (0.3f); fp += u * 0.075f) g.drawVerticalLine ((int) fp, neck.getY(), neck.getBottom());
    g.setColour (juce::Colours::white.withAlpha (0.7f));
    g.fillEllipse (posToX (0.f) - 2.f, cy - neck.getHeight() * 0.28f - 2.f, 4.f, 4.f);
    g.fillEllipse (posToX (0.f) - 2.f, cy + neck.getHeight() * 0.28f - 2.f, 4.f, 4.f);

    // body: two bouts and a waist
    juce::Path bodyPath;
    bodyPath.addEllipse (posToX (0.46f) - 0.17f * u, cy - hu, 0.34f * u, 2.f * hu);
    bodyPath.addEllipse (posToX (0.79f) - 0.21f * u, cy - hl, 0.42f * u, 2.f * hl);
    bodyPath.addRectangle (posToX (0.5f), cy - hu * 0.78f, posToX (0.72f) - posToX (0.5f), hu * 1.56f);
    const bool nylon = bodyType == 4, resonator = bodyType == 6;
    const auto top1 = resonator ? juce::Colour (0xffb9bcc2) : nylon ? juce::Colour (0xffd9a66a) : juce::Colour (0xffeac98e);
    const auto top2 = resonator ? juce::Colour (0xff7d8189) : nylon ? juce::Colour (0xffa76a35) : juce::Colour (0xffc48f4d);
    // stroke first, then fill on top: only the outer edge of the union stays visible (binding)
    g.setColour (juce::Colours::white.withAlpha (0.35f)); g.strokePath (bodyPath, juce::PathStrokeType (7.f));
    g.setColour (juce::Colour (0xff2a1a0e)); g.strokePath (bodyPath, juce::PathStrokeType (5.f));
    g.setGradientFill (juce::ColourGradient (top1, posToX (0.5f), cy - hl, top2, posToX (0.9f), cy + hl, false));
    g.fillPath (bodyPath);

    // sound hole / f-holes / cone
    const float shx = posToX (acousticbody::PosSoundHole);
    if (bodyType == 5)
    {
        for (float sgn : { -1.f, 1.f })
        {
            juce::Path f; const float fx = posToX (0.66f), fy = cy + sgn * hl * 0.5f;
            f.startNewSubPath (fx - u * 0.07f, fy - sgn * 3.f);
            f.cubicTo (fx - u * 0.02f, fy - sgn * 10.f, fx + u * 0.02f, fy + sgn * 10.f, fx + u * 0.07f, fy + sgn * 3.f);
            g.setColour (juce::Colour (0xff1a100a)); g.strokePath (f, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
    }
    else if (resonator)
    {
        const float cr = hl * 0.62f, cx = posToX (0.72f);
        g.setColour (juce::Colour (0xffd7dade)); g.fillEllipse (cx - cr, cy - cr, cr * 2, cr * 2);
        g.setColour (juce::Colour (0xff5d6168));
        for (float k : { 1.f, 0.75f, 0.5f, 0.25f }) g.drawEllipse (cx - cr * k, cy - cr * k, cr * 2 * k, cr * 2 * k, 1.f);
        for (float sgn : { -1.f, 1.f })
            for (int i = 0; i < 5; ++i) g.fillEllipse (shx - 9.f + (float) i * 4.5f, cy + sgn * hu * 0.45f - 1.5f, 3.f, 3.f);
    }
    else
    {
        const float rr = hu * 0.42f;
        g.setColour (juce::Colour (0xff3b2412)); g.drawEllipse (shx - rr - 4.f, cy - rr - 4.f, (rr + 4.f) * 2, (rr + 4.f) * 2, nylon ? 4.f : 2.f);
        g.setColour (juce::Colour (0xff120a05)); g.fillEllipse (shx - rr, cy - rr, rr * 2, rr * 2);
    }
    // bridge and strings
    const float bx = posToX (acousticbody::PosBridge);
    if (! resonator) { g.setColour (juce::Colour (0xff2a1a0e)); g.fillRoundedRectangle (bx - 4.f, cy - hu * 0.55f, 8.f, hu * 1.1f, 2.f); }
    g.setColour (juce::Colour (0xffe9e4da).withAlpha (0.75f));
    for (int i = 0; i < 6; ++i)
    {
        const float sy = cy - neck.getHeight() * 0.36f + (float) i * neck.getHeight() * 0.144f;
        g.drawLine (a.getX(), sy, resonator ? posToX (0.9f) : bx, sy, nylon && i < 3 ? 1.3f : 0.8f);
    }
}

void MicPad::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (r, 6.f);
    auto ga = guitarArea();
    // distance guides
    g.setFont (juce::FontOptions (10.f));
    for (float cm : { 10.f, 25.f, 50.f, 100.f })
    {
        const float y = distToY (cm);
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawHorizontalLine ((int) y, r.getX() + 8.f, r.getRight() - 8.f);
        g.setColour (juce::Colours::white.withAlpha (0.3f)); g.drawText (juce::String ((int) cm) + " cm", (int) r.getX() + 10, (int) y - 12, 50, 12, juce::Justification::left);
    }
    paintGuitar (g, ga);
    // landmarks
    g.setFont (juce::FontOptions (10.f));
    const float ly = getLocalBounds().toFloat().getBottom() - 18.f;
    struct L { float p; const char* t; };
    for (auto l : { L { 0.f, "12TH FRET" }, L { 0.3f, "NECK JOINT" }, L { acousticbody::PosSoundHole, "SOUND HOLE" }, L { acousticbody::PosBridge, "BRIDGE" }, L { 1.f, "LOWER BOUT" } })
    {
        g.setColour (juce::Colours::white.withAlpha (0.4f));
        auto box = juce::Rectangle<int> ((int) posToX (l.p) - 40, (int) ly, 80, 14);
        if (box.getRight() > getWidth() - 6) box.setX (getWidth() - 6 - box.getWidth());
        g.drawText (l.t, box, l.p > 0.95f ? juce::Justification::centredRight : juce::Justification::centred);
    }
    // mics
    for (int m = 0; m < 2; ++m)
    {
        if (! micVisible (m)) continue;
        const auto c = m == 0 ? accent : accent2;
        const auto pt = micPoint (m);
        const float aimY = ga.getCentreY();
        juce::Path beam;
        beam.startNewSubPath (pt.x - 5.f, pt.y + 6.f); beam.lineTo (pt.x - 18.f, aimY); beam.lineTo (pt.x + 18.f, aimY); beam.lineTo (pt.x + 5.f, pt.y + 6.f); beam.closeSubPath();
        g.setColour (c.withAlpha (0.12f)); g.fillPath (beam);
        juce::Path dash; float dl[] = { 3.f, 3.f };
        juce::Path line; line.startNewSubPath (pt.x, pt.y + 6.f); line.lineTo (pt.x, aimY);
        juce::PathStrokeType (1.f).createDashedStroke (dash, line, dl, 2);
        g.setColour (c.withAlpha (0.7f)); g.fillPath (dash);
        g.fillEllipse (pt.x - 3.f, aimY - 3.f, 6.f, 6.f);
        // mic body
        g.setColour (juce::Colour (0xff1a1410)); g.fillRoundedRectangle (pt.x - 7.f, pt.y - 16.f, 14.f, 22.f, 6.f);
        g.setColour (c); g.drawRoundedRectangle (pt.x - 7.f, pt.y - 16.f, 14.f, 22.f, 6.f, dragging == m ? 2.5f : 1.5f);
        g.setFont (juce::FontOptions (11.f, juce::Font::bold)); g.drawText (juce::String (m + 1), (int) pt.x - 7, (int) pt.y - 14, 14, 18, juce::Justification::centred);
        g.setFont (juce::FontOptions (10.f));
        const auto lbl = dist[m]->getCurrentValueAsText() + "  " + pos[m]->getCurrentValueAsText();
        const bool right = pt.x < r.getCentreX();
        g.drawText (lbl, right ? (int) pt.x + 11 : (int) pt.x - 151, (int) pt.y - 14, 140, 14, right ? juce::Justification::left : juce::Justification::right);
    }
}

// ================================================================ editor
void AcousticBodyEditor::addKnob (Knob& k, const juce::String& id, const juce::String& title, const juce::String& tip)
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

void AcousticBodyEditor::addCombo (Combo& c, const juce::String& id, const juce::String& tip)
{
    if (auto* prm = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))) c.box.addItemList (prm->choices, 1);
    c.box.setTooltip (tip);
    addAndMakeVisible (c.box);
    c.att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.box);
}

AcousticBodyEditor::AcousticBodyEditor (AcousticBodyProcessor& p) : AudioProcessorEditor (&p), proc (p), pad (p)
{
    setLookAndFeel (&laf);
    addAndMakeVisible (pad);
    addKnob (m1Pos, "mic1Pos", "POSITION", "Where mic 1 points along the guitar: 12th fret (bright, stringy), sound hole (boomy), bridge (warm, woody), lower bout (thick).");
    addKnob (m1Dist, "mic1Dist", "DISTANCE", "How far mic 1 is from the guitar. Close is detailed with proximity bass; far is even and blends the whole body with the room.");
    addKnob (m2Pos, "mic2Pos", "POSITION", "Where mic 2 points along the guitar.");
    addKnob (m2Dist, "mic2Dist", "DISTANCE", "How far mic 2 is from the guitar. In Stereo pair the further mic also arrives later, like a real spaced pair.");
    addKnob (blend, "blend", "BLEND", "Two-mic blend: balance between mic 1 and mic 2 (both time-aligned).");
    addKnob (width, "width", "WIDTH", "Stereo pair width. 0 folds the pair to mono, above 100% widens it.");
    addKnob (bodyAmt, "bodyAmt", "AMOUNT", "How much body resonance is added to the DI. 100% is a natural guitar, more exaggerates it.");
    addKnob (size, "size", "SIZE", "Shrinks or enlarges the chosen body: bigger moves its air and top resonances lower.");
    addKnob (ring, "ring", "RING", "How long the body resonances ring. Lower is tight and dry, higher is lively and singing.");
    addKnob (piezo, "piezo", "PIEZO TAMER", "Cuts the nasal piezo 'quack' around 1.6 kHz and the brittle top end of an under-saddle pickup.");
    addKnob (lowCut, "lowCut", "LOW CUT", "High-pass filter on the input. Raise it to clean up boom and handling noise.");
    addKnob (di, "di", "DI BLEND", "Blends the cleaned-up DI back in, the classic mic plus DI recording.");
    addKnob (room, "room", "ROOM", "How much of a small room the mics hear. Distant mics pick up more of it.");
    addKnob (roomSize, "roomSize", "ROOM SIZE", "From a vocal booth to a big live room.");
    addKnob (air, "air", "AIR", "High shelf at 10 kHz for sparkle, up to +6 dB.");
    addKnob (mix, "mix", "MIX", "Dry/wet balance with the untouched input.");
    addKnob (output, "output", "OUTPUT", "Output level in dB. Mic changes are already level-matched.");
    addCombo (body, "body", "Guitar body to place the mics around.");
    addCombo (setup, "setup", "Single mic, two mics blended to mono, or a stereo pair (mic 1 left, mic 2 right).");
    addCombo (m1Type, "mic1Type", "Mic 1 model: small condenser (flat, open), large condenser (presence), ribbon (dark, big proximity), dynamic (mid bite), omni (no proximity effect).");
    addCombo (m2Type, "mic2Type", "Mic 2 model.");

    for (int i = 0; i < 3; ++i) ap[i].prepare (acousticbody::allpassSamples (i, proc.sampleRate.load()));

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
    help.setText ("Feed it a DI or piezo acoustic. Drag the mics around the guitar; every placement is level-matched so you can compare by ear.", juce::dontSendNotification);
    addAndMakeVisible (help);

    setResizable (true, true); setResizeLimits (675, 465, 1800, 1240);
    getConstrainer()->setFixedAspectRatio (900.0 / 620.0);
    setSize (900, 620);
    startTimerHz (30);
}

void AcousticBodyEditor::timerCallback()
{
    const int s = (int) proc.apvts.getRawParameterValue ("setup")->load();
    if (s != lastSetup)
    {   // mic 2 controls only matter with two mics; blend and width only in their own setup
        lastSetup = s;
        for (auto* k : { &m2Pos, &m2Dist }) k->s.setEnabled (s > 0);
        m2Type.box.setEnabled (s > 0);
        blend.s.setEnabled (s == 1); width.s.setEnabled (s == 2);
    }
    if (presetBox.getText() != proc.currentPresetName) presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
    updateCurves();
    pad.repaint();
    repaint (respArea.expanded (2));
}

void AcousticBodyEditor::updateCurves()
{
    const auto p = proc.readParams();
    const double rate = proc.sampleRate.load();
    auto same = [] (const acousticbody::Params& a, const acousticbody::Params& b)
    {
        auto eq = [] (float x, float y) { return juce::exactlyEqual (x, y); };
        return a.body == b.body && a.setup == b.setup && eq (a.size, b.size) && eq (a.ring, b.ring) && eq (a.bodyAmt, b.bodyAmt) && eq (a.piezo, b.piezo)
            && eq (a.mic[0].pos, b.mic[0].pos) && eq (a.mic[0].distCm, b.mic[0].distCm) && a.mic[0].type == b.mic[0].type
            && eq (a.mic[1].pos, b.mic[1].pos) && eq (a.mic[1].distCm, b.mic[1].distCm) && a.mic[1].type == b.mic[1].type
            && eq (a.lowCut, b.lowCut) && eq (a.air, b.air);
    };
    if (curvesValid && juce::exactlyEqual (rate, lastRate) && same (p, lastParams)) return;
    if (! juce::exactlyEqual (rate, lastRate)) for (int i = 0; i < 3; ++i) ap[i].prepare (acousticbody::allpassSamples (i, rate));
    lastParams = p; lastRate = rate; curvesValid = true;
    acousticbody::Design d;
    acousticbody::makeDesign (p, rate, d);
    // 4x oversampled in frequency, then smoothed over about 1/6 octave in power (like an analyser)
    constexpr int Over = 4, N = NumPts * Over;
    for (int m = 0; m < 2; ++m)
    {
        double pw[N];
        for (int i = 0; i < N; ++i)
        {
            const double f = 40.0 * std::pow (16000.0 / 40.0, (double) i / (N - 1));
            pw[i] = std::pow (10.0, acousticbody::responseDb (d, rate, m, f, ap) / 10.0);
        }
        for (int i = 0; i < NumPts; ++i)
        {
            const int c = i * (N - 1) / (NumPts - 1);
            const double f = 40.0 * std::pow (16000.0 / 40.0, (double) c / (N - 1));
            const int half = f < 300.0 ? 1 : 6;   // keep the low body peaks sharp, smooth the dense top
            double sum = 0; int cnt = 0;
            for (int k = std::max (0, c - half); k <= std::min (N - 1, c + half); ++k) { sum += pw[k]; ++cnt; }
            curve[m][i] = (float) (10.0 * std::log10 (std::max (1e-12, sum / cnt)));
        }
    }
}

void AcousticBodyEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = acousticbody::getFactoryPresets();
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

void AcousticBodyEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
}

void AcousticBodyEditor::paintResponse (juce::Graphics& g, juce::Rectangle<float> r)
{
    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (r, 6.f);
    auto inner = r.reduced (10.f, 22.f).withTrimmedRight (12.f);
    const float fMin = 40.f, fMax = 16000.f, dbMin = -18.f, dbMax = 18.f;
    auto xOf = [&] (float f) { return inner.getX() + std::log (f / fMin) / std::log (fMax / fMin) * inner.getWidth(); };
    auto yOf = [&] (float d) { return inner.getBottom() - juce::jlimit (0.f, 1.f, (d - dbMin) / (dbMax - dbMin)) * inner.getHeight(); };
    g.setFont (10.f);
    for (float f : { 50.f, 100.f, 200.f, 500.f, 1000.f, 2000.f, 5000.f, 10000.f })
    {
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.drawVerticalLine ((int) xOf (f), inner.getY(), inner.getBottom());
        g.setColour (juce::Colours::white.withAlpha (0.35f));
        g.drawText (f >= 1000.f ? juce::String (f / 1000.f, 0) + "k" : juce::String ((int) f), (int) xOf (f) - 15, (int) inner.getBottom() + 2, 30, 12, juce::Justification::centred);
    }
    for (float d : { -12.f, -6.f, 0.f, 6.f, 12.f })
    {
        g.setColour (juce::Colours::white.withAlpha (juce::approximatelyEqual (d, 0.f) ? 0.18f : 0.07f)); g.drawHorizontalLine ((int) yOf (d), inner.getX(), inner.getRight());
    }
    const int setupNow = (int) proc.apvts.getRawParameterValue ("setup")->load();
    for (int m = (setupNow > 0 ? 1 : 0); m >= 0; --m)
    {
        juce::Path c;
        for (int i = 0; i < NumPts; ++i)
        {
            const float f = fMin * std::pow (fMax / fMin, (float) i / (NumPts - 1));
            const float x = xOf (f), y = yOf (curve[m][i]);
            if (i == 0) c.startNewSubPath (x, y); else c.lineTo (x, y);
        }
        const auto col = m == 0 ? accent : accent2;
        if (m == 0)
        {
            juce::Path fill (c); fill.lineTo (inner.getRight(), inner.getBottom()); fill.lineTo (inner.getX(), inner.getBottom()); fill.closeSubPath();
            g.setGradientFill (juce::ColourGradient (col.withAlpha (0.28f), 0, inner.getY(), col.withAlpha (0.02f), 0, inner.getBottom(), false));
            g.fillPath (fill);
        }
        g.setColour (col); g.strokePath (c, juce::PathStrokeType (m == 0 ? 2.f : 1.6f));
    }
    g.setFont (juce::FontOptions (11.f, juce::Font::bold));
    g.setColour (accent); g.drawText ("MIC 1", (int) r.getX() + 10, (int) r.getY() + 5, 50, 14, juce::Justification::left);
    if (setupNow > 0) { g.setColour (accent2); g.drawText ("MIC 2", (int) r.getX() + 56, (int) r.getY() + 5, 50, 14, juce::Justification::left); }
    g.setColour (juce::Colours::white.withAlpha (0.45f)); g.setFont (juce::FontOptions (10.f));
    g.drawText ("TONE AT THE MIC (level-matched)", r.toNearestInt().reduced (12, 5), juce::Justification::topRight);
    // meters: mic 1, mic 2, output
    const float lv[3] = { proc.micLevel1.load(), proc.micLevel2.load(), proc.outLevel.load() };
    const juce::Colour mc[3] = { accent, accent2, juce::Colours::white };
    for (int i = 0; i < 3; ++i)
    {
        if (i == 1 && setupNow == 0) continue;
        const float l = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (lv[i], -60.f) + 60.f) / 60.f);
        const float x = r.getRight() - 18.f + (float) i * 4.5f, h = inner.getHeight();
        g.setColour (juce::Colours::white.withAlpha (0.06f)); g.fillRect (x, inner.getY(), 3.f, h);
        g.setColour (mc[i].withAlpha (0.85f)); g.fillRect (x, inner.getBottom() - h * l, 3.f, h * l);
    }
}

void AcousticBodyEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    const float s = getWidth() / 900.f;
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("ACOUSTIC BODY", (int) (18 * s), (int) (10 * s), (int) (200 * s), (int) (30 * s), juce::Justification::left);
    paintResponse (g, respArea.toFloat());
    auto panel = [&] (juce::Rectangle<int> r, const char* title, juce::Colour c)
    {
        g.setColour (panelCol); g.fillRoundedRectangle (r.toFloat(), 8.f);
        g.setColour (c.withAlpha (0.9f)); g.setFont (juce::FontOptions (11.f * s, juce::Font::bold));
        g.drawText (title, r.getX() + (int) (10 * s), r.getY() + (int) (4 * s), r.getWidth() - 20, (int) (16 * s), juce::Justification::left);
    };
    panel (mic1Panel, "MIC 1", accent); panel (mic2Panel, "MIC 2", accent2); panel (stereoPanel, "TWO MICS", accent);
    panel (bodyPanel, "BODY", accent); panel (pickupPanel, "PICKUP", accent); panel (roomPanel, "ROOM AND OUTPUT", accent);
}

void AcousticBodyEditor::resized()
{
    const float s = getWidth() / 900.f;
    auto S = [s] (int v) { return (int) (v * s); };
    auto top = getLocalBounds().removeFromTop (S (48)).reduced (S (12), S (8));
    save.setBounds (top.removeFromRight (S (60))); top.removeFromRight (4);
    next.setBounds (top.removeFromRight (S (30))); prev.setBounds (top.removeFromRight (S (30)));
    presetBox.setBounds (top.removeFromRight (S (220)).reduced (4, 0));
    top.removeFromLeft (S (200));
    body.box.setBounds (top.removeFromLeft (S (150)).reduced (4, 0));
    setup.box.setBounds (top.removeFromLeft (S (140)).reduced (4, 0));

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

    // row A: mic pad and tone display
    const int yA = S (50), hA = S (250);
    padArea = { m, yA, (int) (W * 0.6f), hA };
    respArea = { padArea.getRight() + gap, yA, W - padArea.getWidth() - gap, hA };
    pad.setBounds (padArea);

    // row B: mics
    const int yB = yA + hA + gap, hB = S (136);
    mic1Panel = { m, yB, (int) (W * 0.36f), hB };
    mic2Panel = { mic1Panel.getRight() + gap, yB, (int) (W * 0.36f), hB };
    stereoPanel = { mic2Panel.getRight() + gap, yB, W + m - mic2Panel.getRight() - gap, hB };
    auto micRow = [&] (juce::Rectangle<int> panelR, Combo& type, Knob& a, Knob& b)
    {
        auto r = panelR.withTrimmedTop (S (20)).reduced (S (6), 2);
        auto left = r.removeFromLeft ((int) (r.getWidth() * 0.44f));
        type.box.setBounds (left.withSizeKeepingCentre (left.getWidth() - 4, S (26)));
        row ({ &a, &b }, r);
    };
    micRow (mic1Panel, m1Type, m1Pos, m1Dist);
    micRow (mic2Panel, m2Type, m2Pos, m2Dist);
    row ({ &blend, &width }, stereoPanel.withTrimmedTop (S (20)).reduced (S (6), 2));

    // row C: body, pickup, room and output
    const int yC = yB + hB + gap, hC = getHeight() - yC - S (30);
    bodyPanel = { m, yC, (int) (W * 0.27f), hC };
    pickupPanel = { bodyPanel.getRight() + gap, yC, (int) (W * 0.27f), hC };
    roomPanel = { pickupPanel.getRight() + gap, yC, W + m - pickupPanel.getRight() - gap, hC };
    row ({ &bodyAmt, &size, &ring }, bodyPanel.withTrimmedTop (S (20)).reduced (S (6), 2));
    row ({ &piezo, &lowCut, &di }, pickupPanel.withTrimmedTop (S (20)).reduced (S (6), 2));
    row ({ &room, &roomSize, &air, &mix, &output }, roomPanel.withTrimmedTop (S (20)).reduced (S (6), 2));
    help.setBounds (getLocalBounds().removeFromBottom (S (26)));
}
