#include "PluginEditor.h"

namespace
{
const juce::Colour bg1 (0xff121417), bg2 (0xff23272e), panel (0xff1b1e24), ink (0xffe9e4d8);
const juce::Colour cOsc (0xff8fb8de), cFilt (0xffe8c547), cEnv (0xffe0874a), cLfo (0xff9b8be0);
const juce::Colour cGlide (0xff6cc5b0), cFx (0xffd9605a), cSeq (0xffb5d96a);
constexpr int kBaseW = 1120, kBaseH = 660;

juce::String noteName (int n)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1);
}
}

MlLookAndFeel::MlLookAndFeel()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff2a2f37));
    setColour (juce::ComboBox::outlineColourId, juce::Colours::white.withAlpha (0.12f));
    setColour (juce::ComboBox::textColourId, ink);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1e2228));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, cFilt.withAlpha (0.45f));
    setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2a2f37));
    setColour (juce::TextButton::textColourOffId, ink);
    setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff0e1013));
    setColour (juce::TooltipWindow::textColourId, ink);
}

void MlLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s)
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
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff474d57), cx, cy - ir, juce::Colour (0xff17191d), cx, cy + ir, false));
    g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
    juce::Path p; p.addRoundedRectangle (-1.5f, -ir, 3.f, ir * 0.6f, 1.2f);
    g.setColour (ink); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
}

void MlLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool highlighted, bool)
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
// Step grid
namespace { constexpr int kLo = -12, kHi = 24; constexpr float kRowH = 18.f; }

juce::Rectangle<float> StepGrid::noteArea() const
{
    return getLocalBounds().toFloat().withTrimmedBottom (kRowH * 3.f * scale + 4.f * scale);
}
int StepGrid::stepAt (float x) const
{
    return juce::jlimit (0, ml::kMaxSteps - 1, (int) (x / ((float) getWidth() / (float) ml::kMaxSteps)));
}
int StepGrid::noteAtY (float y) const
{
    auto a = noteArea().reduced (0, 6.f * scale);
    const float t = juce::jlimit (0.f, 1.f, (a.getBottom() - y) / a.getHeight());
    return kLo + juce::roundToInt (t * (float) (kHi - kLo));
}

void StepGrid::refresh (int step, int length)
{
    if (step != playing || length != len) { playing = step; len = length; repaint(); }
}

void StepGrid::paint (juce::Graphics& g)
{
    const auto pat = proc.getPattern();
    const float cw = (float) getWidth() / (float) ml::kMaxSteps;
    auto na = noteArea();
    auto a = na.reduced (0, 6.f * scale);
    auto yOf = [&] (int n) { return a.getBottom() - (float) (n - kLo) / (float) (kHi - kLo) * a.getHeight(); };
    const int root = proc.readParams().seqRoot;

    g.setColour (juce::Colours::black.withAlpha (0.3f)); g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.f * scale);
    for (int o : { -12, 0, 12, 24 })
    {
        g.setColour (juce::Colours::white.withAlpha (o == 0 ? 0.14f : 0.06f));
        g.drawHorizontalLine ((int) yOf (o), 0.f, (float) getWidth());
    }
    for (int i = 0; i < ml::kMaxSteps; ++i)
    {
        const auto& st = pat[(size_t) i];
        auto col = juce::Rectangle<float> (cw * (float) i, 0, cw, (float) getHeight());
        const bool inLen = i < len;
        if (i % 4 == 0) { g.setColour (juce::Colours::white.withAlpha (0.05f)); g.fillRect (col.withWidth (1.f)); }
        if (i == playing) { g.setColour (cSeq.withAlpha (0.16f)); g.fillRect (col.reduced (1.f, 0)); }
        const float alpha = inLen ? 1.f : 0.3f;
        // note blob
        const float y = yOf (st.note);
        auto blob = juce::Rectangle<float> (col.getX() + cw * 0.14f, y - 5.f * scale, cw * 0.72f, 10.f * scale);
        auto c = st.accent ? cFilt : cSeq;
        if (st.gate)
        {
            g.setColour (c.withAlpha (0.25f * alpha)); g.fillRect (blob.withBottom (yOf (kLo) + 4.f * scale).withTop (y));
            g.setColour (c.withAlpha (alpha)); g.fillRoundedRectangle (blob, 3.f * scale);
            if (st.slide && i + 1 < ml::kMaxSteps)
            {   // draw the slide into the next step
                const float y2 = yOf (pat[(size_t) i + 1].note);
                g.setColour (cGlide.withAlpha (0.9f * alpha));
                g.drawLine (blob.getRight(), y, col.getRight() + cw * 0.14f, y2, 2.f * scale);
            }
        }
        else
        {
            g.setColour (ink.withAlpha (0.25f * alpha)); g.drawRoundedRectangle (blob, 3.f * scale, 1.f);
        }
        g.setColour (ink.withAlpha ((st.gate ? 0.75f : 0.3f) * alpha)); g.setFont (juce::FontOptions (9.5f * scale, juce::Font::bold));
        g.drawText (noteName (root + st.note), col.withY (na.getY() + 1.f).withHeight (12.f * scale), juce::Justification::centred);

        // toggle rows
        const char* names[] = { "GATE", "ACC", "SLIDE" };
        const bool vals[] = { st.gate, st.accent, st.slide };
        const juce::Colour cols[] = { cSeq, cFilt, cGlide };
        for (int r = 0; r < 3; ++r)
        {
            auto cell = juce::Rectangle<float> (col.getX(), na.getBottom() + 4.f * scale + kRowH * scale * (float) r, cw, kRowH * scale).reduced (2.f * scale, 1.5f * scale);
            g.setColour (vals[r] ? cols[r].withAlpha (0.85f * alpha) : juce::Colours::white.withAlpha (0.06f));
            g.fillRoundedRectangle (cell, 3.f * scale);
            if (i == 0 || vals[r])
            {
                g.setColour (vals[r] ? juce::Colours::black.withAlpha (0.75f) : ink.withAlpha (0.35f));
                g.setFont (juce::FontOptions (8.5f * scale, juce::Font::bold));
                g.drawText (names[r], cell, juce::Justification::centred);
            }
        }
    }
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    const int i = stepAt ((float) e.x);
    auto pat = proc.getPattern();
    auto na = noteArea();
    dragStep = i;
    if ((float) e.y < na.getBottom())
    {
        dragRow = -1;
        pat[(size_t) i].note = noteAtY ((float) e.y);
        pat[(size_t) i].gate = true;
    }
    else
    {
        dragRow = juce::jlimit (0, 2, (int) (((float) e.y - na.getBottom() - 4.f * scale) / (kRowH * scale)));
        auto& st = pat[(size_t) i];
        bool& v = dragRow == 0 ? st.gate : dragRow == 1 ? st.accent : st.slide;
        v = ! v; dragValue = v;
    }
    proc.setPattern (pat);
    repaint();
}

void StepGrid::mouseDrag (const juce::MouseEvent& e)
{
    const int i = stepAt ((float) e.x);
    auto pat = proc.getPattern();
    if (dragRow < 0)
    {
        pat[(size_t) i].note = noteAtY ((float) e.y);
        if (i != dragStep) pat[(size_t) i].gate = true;
    }
    else
    {
        auto& st = pat[(size_t) i];
        (dragRow == 0 ? st.gate : dragRow == 1 ? st.accent : st.slide) = dragValue;   // paint across steps
    }
    dragStep = i;
    proc.setPattern (pat);
    repaint();
}

void StepGrid::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const int i = stepAt ((float) e.x);
    auto pat = proc.getPattern();
    pat[(size_t) i].note = juce::jlimit (kLo, kHi, pat[(size_t) i].note + (w.deltaY > 0 ? 1 : -1));
    proc.setPattern (pat);
    repaint();
}

// ------------------------------------------------------------------------------------------------
MonoLabEditor::Knob& MonoLabEditor::knob (const char* id, const juce::String& title, const juce::String& tip, juce::Colour c)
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

MonoLabEditor::Toggle& MonoLabEditor::toggle (const char* id, const juce::String& text, const juce::String& tip, juce::Colour c)
{
    toggles.push_back (std::make_unique<Toggle>());
    auto& t = *toggles.back();
    t.b.setButtonText (text); t.b.setTooltip (tip);
    t.b.setColour (juce::ToggleButton::tickColourId, c);
    t.att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, id, t.b);
    addAndMakeVisible (t.b);
    return t;
}

MonoLabEditor::Combo& MonoLabEditor::combo (const char* id, const juce::String& title, const juce::String& tip)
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

MonoLabEditor::MonoLabEditor (MonoLabProcessor& p) : AudioProcessorEditor (&p), proc (p), grid (p)
{
    setLookAndFeel (&laf);
    auto K = [] (Section& s, Knob& k, int col, int row) { s.cells.push_back ({ &k, nullptr, nullptr, col, row }); };
    auto C = [] (Section& s, Combo& c, int col, int row) { s.cells.push_back ({ nullptr, &c, nullptr, col, row }); };
    auto T = [] (Section& s, Toggle& t, int col, int row) { s.cells.push_back ({ nullptr, nullptr, &t, col, row }); };

    {
        Section s { "OSCILLATOR", cOsc, 3, {}, {} };
        K (s, knob ("wave", "WAVE", "Blend from saw (classic acid) to square (hollow, rubbery).", cOsc), 0, 0);
        K (s, knob ("pw", "PW", "Pulse width of the square. 50% is hollow; narrow is nasal.", cOsc), 1, 0);
        K (s, knob ("sub", "SUB", "Square one octave down, for weight under the bass line.", cOsc), 2, 0);
        K (s, knob ("noise", "NOISE", "White noise into the filter: breath and grit.", cOsc), 0, 1);
        K (s, knob ("tune", "TUNE", "Coarse tune in semitones.", cOsc), 1, 1);
        K (s, knob ("fine", "FINE", "Fine tune in cents.", cOsc), 2, 1);
        rowA.push_back (std::move (s));
    }
    {
        Section s { "FILTER", cFilt, 5, {}, {} };
        K (s, knob ("cutoff", "CUTOFF", "Filter cutoff. The envelope, accent, key tracking and LFO all move it from here.", cFilt), 0, 0);
        K (s, knob ("reso", "RESO", "Resonance. Above about 95% the filter self-oscillates and whistles at the cutoff.", cFilt), 1, 0);
        K (s, knob ("envmod", "ENV MOD", "How far the filter envelope opens the cutoff (up to 4.5 octaves). The squelch.", cFilt), 2, 0);
        K (s, knob ("decay", "DECAY", "Filter envelope decay. Accented notes use a short decay of their own, like the 303.", cFilt), 3, 0);
        C (s, combo ("model", "MODEL", "Ladder 24: Moog-style transistor ladder, fat and steep. Ladder 12: the same ladder from its 2-pole tap, brighter. "
                                       "Diode Acid: 303-style diode ladder, rounder resonance and the classic squelch."), 0, 1);
        s.cells.back().span = 2;
        K (s, knob ("accent", "ACCENT", "How hard accented steps (or notes with velocity above 100) hit: louder, and the filter jumps. Accents in a row build up.", cFilt), 4, 0);
        K (s, knob ("fdrive", "DRIVE", "Drive into the filter. Pushes the ladder into its round, warm saturation.", cFilt), 2, 1);
        K (s, knob ("keytrack", "KEY TRK", "How much the cutoff follows the note. 100% tracks exactly (play a self-oscillating filter in tune).", cFilt), 3, 1);
        rowA.push_back (std::move (s));
    }
    {
        Section s { "ENVELOPES", cEnv, 4, {}, {} };
        K (s, knob ("fattack", "F ATK", "Filter envelope attack.", cEnv), 0, 0);
        K (s, knob ("fsustain", "F SUS", "Filter envelope sustain. 0 for plucks and acid.", cEnv), 1, 0);
        K (s, knob ("frelease", "F REL", "Filter envelope release after the gate closes.", cEnv), 2, 0);
        K (s, knob ("glide", "GLIDE", "Glide time. Slides in the sequencer use this time too (60 ms if it is off).", cGlide), 3, 0);
        K (s, knob ("aattack", "A ATK", "Amp attack.", cEnv), 0, 1);
        K (s, knob ("adecay", "A DEC", "Amp decay.", cEnv), 1, 1);
        K (s, knob ("asustain", "A SUS", "Amp sustain.", cEnv), 2, 1);
        K (s, knob ("arelease", "A REL", "Amp release.", cEnv), 3, 1);
        rowA.push_back (std::move (s));
    }
    {
        Section s { "LFO", cLfo, 3, {}, {} };
        C (s, combo ("lfoshape", "SHAPE", "LFO waveform. S&H picks a new random value each cycle."), 0, 0);
        C (s, combo ("lfosync", "SYNC", "Free runs at Rate; a note value locks the LFO to the host tempo and bar."), 1, 0);
        K (s, knob ("lforate", "RATE", "LFO rate when Sync is Free.", cLfo), 2, 0);
        K (s, knob ("lfocut", "> CUTOFF", "LFO to cutoff, up to +-3 octaves. Use a synced square or S&H for rhythmic filter moves.", cLfo), 0, 1);
        K (s, knob ("lfopitch", "> PITCH", "LFO to pitch (vibrato). The mod wheel adds a little vibrato too.", cLfo), 1, 1);
        K (s, knob ("lfopw", "> PW", "LFO to pulse width (with Wave towards square).", cLfo), 2, 1);
        rowB.push_back (std::move (s));
    }
    {
        Section s { "VOICE", cGlide, 2, {}, {} };
        C (s, combo ("glidemode", "GLIDE", "Legato: glide only between overlapping notes (303 slide). Always: every note glides from the last."), 0, 0);
        C (s, combo ("trigmode", "TRIGGER", "Retrigger: every note restarts the envelopes. Legato: overlapping notes keep them running."), 1, 0);
        K (s, knob ("drive", "DIST", "Distortion after the amp.", cFx), 0, 1);
        C (s, combo ("drivetype", "TYPE", "Overdrive: warm, asymmetric. Distortion: harder clipping. Fuzz: rectified, buzzy, octave-up edge."), 1, 1);
        rowB.push_back (std::move (s));
    }
    {
        Section s { "DELAY", cFx, 3, {}, {} };
        T (s, toggle ("dlyon", "DELAY", "Tempo-synced ping-pong delay.", cFx), 0, 0);
        C (s, combo ("dlytime", "TIME", "Delay time in note values at the host tempo. 3/16 is the classic acid echo."), 1, 0);
        K (s, knob ("dlyfb", "FEEDBACK", "Delay feedback (echoes bounce left and right).", cFx), 2, 0);
        K (s, knob ("dlymix", "MIX", "Echo level.", cFx), 0, 1);
        K (s, knob ("dlytone", "TONE", "Low-pass in the feedback: lower is darker, dub-style echoes.", cFx), 1, 1);
        K (s, knob ("volume", "VOLUME", "Output level.", ink), 2, 1);
        rowB.push_back (std::move (s));
    }
    {
        Section s { "SEQUENCER", cSeq, 3, {}, {} };
        C (s, combo ("seqmode", "MODE", "Off: play from MIDI. Play on Key: hold a key to run the pattern from that note. "
                                        "Play with Host: runs while the transport plays, from Root (a held key transposes it)."), 0, 0);
        C (s, combo ("seqrate", "RATE", "Step length."), 1, 0);
        K (s, knob ("seqlen", "LENGTH", "Number of steps before the pattern loops.", cSeq), 2, 0);
        K (s, knob ("swing", "SWING", "Delays every second step. 50% is straight.", cSeq), 0, 1);
        K (s, knob ("seqgate", "GATE", "Note length as a share of the step. Slides hold the gate into the next step.", cSeq), 1, 1);
        K (s, knob ("seqroot", "ROOT", "Root note for Play with Host.", cSeq), 2, 1);
        rowB.push_back (std::move (s));
    }

    addAndMakeVisible (grid);
    for (auto* b : { &randomBtn, &clearBtn, &leftBtn, &rightBtn, &upBtn, &downBtn }) addAndMakeVisible (*b);
    randomBtn.setTooltip ("Generate a new acid line (minor pentatonic, random accents and slides).");
    clearBtn.setTooltip ("Reset every step to the root, gate on, no accents or slides.");
    leftBtn.setTooltip ("Rotate the pattern one step left."); rightBtn.setTooltip ("Rotate the pattern one step right.");
    upBtn.setTooltip ("Move every step up an octave (where it fits)."); downBtn.setTooltip ("Move every step down an octave (where it fits).");
    randomBtn.onClick = [this] { randomPattern(); };
    clearBtn.onClick = [this] { ml::Pattern pat; for (auto& s : pat) s = ml::Step(); proc.setPattern (pat); grid.repaint(); };
    auto rotate = [this] (int d)
    {
        auto pat = proc.getPattern(); ml::Pattern out;
        const int len = juce::jlimit (1, ml::kMaxSteps, proc.readParams().seqLen);
        out = pat;
        for (int i = 0; i < len; ++i) out[(size_t) ((i + d + len) % len)] = pat[(size_t) i];
        proc.setPattern (out); grid.repaint();
    };
    leftBtn.onClick = [rotate] { rotate (-1); };
    rightBtn.onClick = [rotate] { rotate (1); };
    auto octave = [this] (int d)
    {
        auto pat = proc.getPattern();
        for (auto& s : pat) if (s.note + d >= -12 && s.note + d <= 24) s.note += d;
        proc.setPattern (pat); grid.repaint();
    };
    upBtn.onClick = [octave] { octave (12); };
    downBtn.onClick = [octave] { octave (-12); };

    addAndMakeVisible (presetBox); addAndMakeVisible (prev); addAndMakeVisible (next); addAndMakeVisible (save);
    refreshPresetMenu();
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id >= 1 && id < 1000) proc.applyFactory (id - 1);
        else if (id >= 1000) proc.loadUserPreset (presetBox.getText());
        grid.repaint();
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
    help.setText ("Hover a control for help. Double-click a knob to reset it. Drag a step's note; click GATE / ACC / SLIDE to toggle.", juce::dontSendNotification);
    addAndMakeVisible (help);

    setResizable (true, true);
    setResizeLimits (840, 495, 1960, 1155);
    getConstrainer()->setFixedAspectRatio ((double) kBaseW / kBaseH);
    setSize (kBaseW, kBaseH);
    startTimerHz (30);
}

MonoLabEditor::~MonoLabEditor() { setLookAndFeel (nullptr); }

void MonoLabEditor::randomPattern()
{
    static const int scale[] = { 0, 0, 0, 3, 5, 7, 10, 12, 12, 15 };
    ml::Pattern pat;
    for (auto& s : pat)
    {
        s.note = scale[rng.nextInt ((int) std::size (scale))];
        if (rng.nextFloat() < 0.12f) s.note -= 12;
        s.gate = rng.nextFloat() < 0.8f;
        s.accent = rng.nextFloat() < 0.3f;
        s.slide = rng.nextFloat() < 0.22f;
    }
    pat[0].gate = true;
    proc.setPattern (pat);
    grid.repaint();
}

void MonoLabEditor::timerCallback()
{
    const float v = proc.outLevel();
    mOut = v > mOut ? v : mOut * 0.85f + v * 0.15f;
    if (! presetBox.isPopupActive() && presetBox.getText() != proc.currentPresetName)
        presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
    const auto p = proc.readParams();
    grid.refresh (p.seqMode != 0 ? proc.currentStep() : -1, p.seqLen);
    repaint (curveArea.expanded (4));
}

void MonoLabEditor::refreshPresetMenu()
{
    presetBox.clear (juce::dontSendNotification);
    auto& all = ml::getFactoryPresets();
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

void MonoLabEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setText (proc.currentPresetName, juce::dontSendNotification);
    grid.repaint();
}

void MonoLabEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (bg2, 0, 0, bg1, 0, (float) getHeight(), false)); g.fillAll();
    const float s = (float) getWidth() / kBaseW;
    g.setColour (ink); g.setFont (juce::FontOptions (22.f * s, juce::Font::bold));
    g.drawText ("MONO LAB", juce::roundToInt (18 * s), juce::roundToInt (10 * s), juce::roundToInt (200 * s), juce::roundToInt (28 * s), juce::Justification::left);
    g.setColour (ink.withAlpha (0.45f)); g.setFont (juce::FontOptions (11.f * s));
    g.drawText ("ladder and acid mono synth", juce::roundToInt (140 * s), juce::roundToInt (12 * s), juce::roundToInt (220 * s), juce::roundToInt (28 * s), juce::Justification::left);

    for (auto* row : { &rowA, &rowB })
        for (auto& sec : *row)
        {
            auto r = sec.bounds.toFloat();
            g.setColour (panel); g.fillRoundedRectangle (r, 6.f * s);
            g.setColour (sec.colour.withAlpha (0.8f)); g.fillRoundedRectangle (r.withHeight (3.f * s), 1.5f);
            g.setColour (ink.withAlpha (0.85f)); g.setFont (juce::FontOptions (12.f * s, juce::Font::bold));
            g.drawText (sec.title, r.withHeight (24.f * s).reduced (8.f * s, 0), juce::Justification::centredLeft);
        }
    {
        auto r = seqArea.toFloat();
        g.setColour (panel); g.fillRoundedRectangle (r, 6.f * s);
        g.setColour (cSeq.withAlpha (0.8f)); g.fillRoundedRectangle (r.withHeight (3.f * s), 1.5f);
        g.setColour (ink.withAlpha (0.85f)); g.setFont (juce::FontOptions (12.f * s, juce::Font::bold));
        g.drawText ("PATTERN", r.withHeight (24.f * s).reduced (8.f * s, 0), juce::Justification::centredLeft);
    }

    // filter response, with the live (modulated) cutoff
    const auto p = proc.readParams();
    {
        auto r = curveArea.toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.35f)); g.fillRoundedRectangle (r, 6.f * s);
        auto in = r.reduced (8.f * s, 6.f * s);
        auto xOf = [&] (double f) { return in.getX() + (float) (std::log (f / 20.0) / std::log (1000.0)) * in.getWidth(); };
        auto yOf = [&] (double db) { return in.getY() + 0.25f * in.getHeight() - (float) (db / 24.0) * in.getHeight() * 0.5f; };
        g.setFont (juce::FontOptions (9.5f * s));
        for (double f : { 100.0, 1000.0, 10000.0 })
        {
            g.setColour (juce::Colours::white.withAlpha (0.06f)); g.drawVerticalLine ((int) xOf (f), in.getY(), in.getBottom());
            g.setColour (ink.withAlpha (0.3f));
            g.drawText (f >= 1000 ? juce::String ((int) (f / 1000)) + "k" : juce::String ((int) f), (int) xOf (f) + 2, (int) in.getBottom() - (int) (12 * s), 30, (int) (12 * s), juce::Justification::left);
        }
        g.setColour (juce::Colours::white.withAlpha (0.12f)); g.drawHorizontalLine ((int) yOf (0), in.getX(), in.getRight());
        auto draw = [&] (double fc, juce::Colour c, float w, bool fillIt)
        {
            juce::Path path, fill;
            const int N = 180;
            for (int i = 0; i <= N; ++i)
            {
                const double f = 20.0 * std::pow (1000.0, (double) i / N);
                const float x = in.getX() + in.getWidth() * (float) i / N;
                const float y = juce::jlimit (in.getY(), in.getBottom(), yOf (ml::filterResponseDb (p.model, fc, p.reso, f)));
                if (i == 0) { path.startNewSubPath (x, y); fill.startNewSubPath (x, in.getBottom()); fill.lineTo (x, y); }
                else { path.lineTo (x, y); fill.lineTo (x, y); }
            }
            fill.lineTo (in.getRight(), in.getBottom()); fill.closeSubPath();
            if (fillIt) { g.setColour (c.withAlpha (0.12f)); g.fillPath (fill); }
            g.setColour (c); g.strokePath (path, juce::PathStrokeType (w * s));
        };
        draw (p.cutoff, cFilt.withAlpha (0.35f), 1.2f, false);
        const float live = proc.cutoffNow();
        draw (live > 10.f ? juce::jlimit (20.0, 20000.0, (double) live) : (double) p.cutoff, cFilt, 2.f, true);
        g.setColour (ink.withAlpha (0.45f)); g.setFont (juce::FontOptions (10.f * s, juce::Font::bold));
        static const char* names[] = { "LADDER 24", "LADDER 12", "DIODE ACID" };
        g.drawText (names[juce::jlimit (0, 2, p.model)], in.toNearestInt().reduced (4), juce::Justification::topLeft);
        // output meter
        auto m = in.removeFromRight (6.f * s).withTrimmedTop (16.f * s);
        g.setColour (juce::Colours::white.withAlpha (0.07f)); g.fillRoundedRectangle (m, 2.f);
        const float lvl = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (mOut, -60.f) + 60.f) / 60.f);
        g.setColour (mOut > 0.98f ? cFx : cSeq); g.fillRoundedRectangle (m.withTop (m.getBottom() - lvl * m.getHeight()), 2.f);
    }
}

void MonoLabEditor::resized()
{
    const float s = (float) getWidth() / kBaseW;
    auto S = [s] (float v) { return juce::roundToInt (v * s); };
    grid.scale = s;

    auto top = getLocalBounds().removeFromTop (S (48)).reduced (S (12), S (9));
    save.setBounds (top.removeFromRight (S (60))); top.removeFromRight (S (4));
    next.setBounds (top.removeFromRight (S (30))); prev.setBounds (top.removeFromRight (S (30)));
    presetBox.setBounds (top.removeFromRight (S (240)).reduced (S (4), 0));

    auto area = getLocalBounds().withTrimmedTop (S (50)).withTrimmedBottom (S (24)).reduced (S (12), 0);
    const int gap = S (8);
    auto a = area.removeFromTop (S (205)); area.removeFromTop (gap);
    auto b = area.removeFromTop (S (205)); area.removeFromTop (gap);
    seqArea = area;
    curveArea = a.removeFromRight (S (230)); a.removeFromRight (gap);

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
            const float cw = (float) inner.getWidth() / (float) sec.cols, rh = (float) inner.getHeight() / 2.f;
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
                else if (c.combo != nullptr)
                {
                    c.combo->name.setBounds (r.removeFromTop (S (15)));
                    c.combo->name.setFont (juce::FontOptions (10.5f * s, juce::Font::bold));
                    c.combo->c.setBounds (r.withSizeKeepingCentre (r.getWidth() - S (8), juce::jmin (r.getHeight(), S (26))).translated (0, -S (8)));
                }
                else if (c.toggle != nullptr)
                {
                    r.removeFromTop (S (15));
                    c.toggle->b.setBounds (r.withSizeKeepingCentre (r.getWidth() - S (8), juce::jmin (r.getHeight(), S (28))).translated (0, -S (8)));
                }
            }
        }
    };
    layoutRow (rowA, a);
    layoutRow (rowB, b);

    auto sq = seqArea.reduced (S (8), S (6));
    sq.removeFromTop (S (20));
    auto btns = sq.removeFromRight (S (130));
    sq.removeFromRight (S (8));
    grid.setBounds (sq);
    const int bh = (btns.getHeight() - S (4) * 2) / 3;
    auto row1 = btns.removeFromTop (bh); btns.removeFromTop (S (4));
    auto row2 = btns.removeFromTop (bh); btns.removeFromTop (S (4));
    auto row3 = btns;
    randomBtn.setBounds (row1.removeFromLeft (row1.getWidth() / 2).reduced (S (2), 0)); clearBtn.setBounds (row1.reduced (S (2), 0));
    leftBtn.setBounds (row2.removeFromLeft (row2.getWidth() / 2).reduced (S (2), 0)); rightBtn.setBounds (row2.reduced (S (2), 0));
    downBtn.setBounds (row3.removeFromLeft (row3.getWidth() / 2).reduced (S (2), 0)); upBtn.setBounds (row3.reduced (S (2), 0));

    help.setBounds (getLocalBounds().removeFromBottom (S (22)));
}
