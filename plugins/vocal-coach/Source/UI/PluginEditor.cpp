#include "PluginEditor.h"

namespace
{
const juce::Colour bg (0xff14161c), panel (0xff1d2029), panelEdge (0xff2c303c), text (0xffe8eaf0), dim (0xff8a90a2),
                   accent (0xff5ad1c4), good (0xff5fd68b), warn (0xffffc85a), bad (0xffff6b6b), sungCol (0xff7fb2ff);

juce::String noteText (int n) { return juce::String (vc::noteLabel (n)); }

void card (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    g.setColour (panel); g.fillRoundedRectangle (r.toFloat(), 8.f);
    g.setColour (panelEdge); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 8.f, 1.f);
    g.setColour (dim); g.setFont (juce::FontOptions (12.f, juce::Font::bold));
    g.drawText (title.toUpperCase(), r.getX() + 12, r.getY() + 6, r.getWidth() - 24, 16, juce::Justification::centredLeft);
}
}

VocalCoachEditor::VocalCoachEditor (VocalCoachProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setSize (940, 650);
    setWantsKeyboardFocus (true);

    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.applyFactory (presetBox.getSelectedId() - 1); };
    modeBox.addItemList ({ "Exercise", "Follow MIDI", "Free Sing" }, 1);
    for (int i = 0; i < vc::numExercises(); ++i) exerciseBox.addItem (juce::String (vc::exercises()[(size_t) i].category == 0 ? "Warm-up: " : "Sing: ") + vc::exercises()[(size_t) i].name, i + 1);
    rangeBox.addItemList ({ "Low (bass, baritone)", "Mid", "High (soprano, whistle)" }, 1);
    for (auto* c : { &presetBox, &modeBox, &exerciseBox, &rangeBox }) addAndMakeVisible (*c);

    for (auto* b : { &prevBtn, &nextBtn, &runBtn, &fitBtn, &resetRangeBtn, &resetScoreBtn }) addAndMakeVisible (*b);
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    runBtn.onClick = [this] { toggleRun(); };
    fitBtn.onClick = [this] { proc.fitToRange(); };
    resetRangeBtn.onClick = [this] { proc.resetRange(); };
    resetScoreBtn.onClick = [this] { proc.resetScore(); showResult = false; };

    for (auto* t : { &guideBtn, &octaveBtn, &loopBtn, &monitorBtn }) { t->setColour (juce::ToggleButton::textColourId, text); t->setColour (juce::ToggleButton::tickColourId, accent); addAndMakeVisible (*t); }
    for (auto* s : { &rootSlider, &tempoSlider, &tolSlider, &guideVolSlider, &trimSlider, &gateSlider }) {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 62, 20);
        s->setColour (juce::Slider::trackColourId, accent); s->setColour (juce::Slider::thumbColourId, text);
        s->setColour (juce::Slider::textBoxTextColourId, text); s->setColour (juce::Slider::textBoxOutlineColourId, panelEdge);
        addAndMakeVisible (*s);
    }
    for (auto* l : { &rootLabel, &tempoLabel, &tolLabel, &guideVolLabel, &trimLabel, &gateLabel, &rangeLabel }) {
        l->setColour (juce::Label::textColourId, dim); l->setFont (juce::FontOptions (12.f)); addAndMakeVisible (*l);
    }

    auto& v = proc.apvts;
    modeAtt = std::make_unique<CA> (v, "mode", modeBox); exerciseAtt = std::make_unique<CA> (v, "exercise", exerciseBox);
    rangeAtt = std::make_unique<CA> (v, "range", rangeBox);
    rootAtt = std::make_unique<SA> (v, "root", rootSlider); tempoAtt = std::make_unique<SA> (v, "bpm", tempoSlider);
    tolAtt = std::make_unique<SA> (v, "tolerance", tolSlider); guideVolAtt = std::make_unique<SA> (v, "guidevol", guideVolSlider);
    trimAtt = std::make_unique<SA> (v, "trim", trimSlider); gateAtt = std::make_unique<SA> (v, "gate", gateSlider);
    guideAtt = std::make_unique<BA> (v, "guide", guideBtn); octaveAtt = std::make_unique<BA> (v, "octave", octaveBtn);
    loopAtt = std::make_unique<BA> (v, "loop", loopBtn); monitorAtt = std::make_unique<BA> (v, "monitor", monitorBtn);
    rootSlider.updateText();
    rootSlider.textFromValueFunction = [] (double v) { return noteText ((int) v); };
    rootSlider.valueFromTextFunction = [] (const juce::String& t) {
        for (int n = 0; n < 128; ++n) if (noteText (n).equalsIgnoreCase (t.trim())) return (double) n;
        return t.getDoubleValue();
    };
    rootSlider.updateText();
    startTimerHz (30);
}

void VocalCoachEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.getCurrentProgram() + d + n) % n);
}

void VocalCoachEditor::toggleRun()
{
    const auto mode = juce::roundToInt (proc.apvts.getRawParameterValue ("mode")->load());
    if (mode == 2) return;
    const int ph = proc.core.phase.load();
    if (mode == 0 && (ph == vc::Sequencer::CountIn || ph == vc::Sequencer::Running)) proc.stopRun();
    else { showResult = false; proc.startRun(); }
}

bool VocalCoachEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::spaceKey) { toggleRun(); return true; }
    return false;
}

void VocalCoachEditor::timerCallback()
{
    proc.pollRun();
    if (proc.runJustFinished()) showResult = true;
    if (proc.getCurrentProgram() != lastPreset) { lastPreset = proc.getCurrentProgram(); presetBox.setSelectedId (lastPreset + 1, juce::dontSendNotification); }
    const int mode = juce::roundToInt (proc.apvts.getRawParameterValue ("mode")->load());
    const int ph = proc.core.phase.load();
    const bool active = ph == vc::Sequencer::CountIn || ph == vc::Sequencer::Running;
    runBtn.setButtonText (mode == 0 ? (active ? "Stop" : "Start") : mode == 1 ? "New attempt" : "Listening...");
    runBtn.setEnabled (mode != 2);
    loopBtn.setEnabled (mode == 0); tempoSlider.setEnabled (mode == 0); exerciseBox.setEnabled (mode == 0);
    const float pk = proc.core.tech.peakDb();
    meterPeak = pk;
    repaint();
}

void VocalCoachEditor::resized()
{
    auto r = getLocalBounds().reduced (12);
    auto top = r.removeFromTop (36);
    top.removeFromLeft (170);
    prevBtn.setBounds (top.removeFromLeft (28)); presetBox.setBounds (top.removeFromLeft (250).reduced (2, 0)); nextBtn.setBounds (top.removeFromLeft (28));
    top.removeFromLeft (18);
    modeBox.setBounds (top.removeFromLeft (120).reduced (2, 0));
    exerciseBox.setBounds (top.removeFromLeft (280).reduced (2, 0));
    r.removeFromTop (8);
    auto mid = r.removeFromTop (262);
    rollArea = mid.removeFromLeft (640);
    mid.removeFromLeft (12);
    tunerArea = mid.removeFromTop (120);
    mid.removeFromTop (8);
    scoreArea = mid;
    r.removeFromTop (8);

    // controls strip
    auto strip = r.removeFromTop (96);
    {
        auto left = strip.removeFromLeft (190);
        runBtn.setBounds (left.removeFromTop (34).reduced (0, 0));
        left.removeFromTop (6);
        fitBtn.setBounds (left.removeFromTop (26)); left.removeFromTop (4);
        resetScoreBtn.setBounds (left.removeFromTop (22));
        strip.removeFromLeft (12);
        auto sl = strip.removeFromLeft (470);
        auto row = [&sl] (juce::Label& l, juce::Slider& s) {
            auto rr = sl.removeFromTop (30);
            l.setBounds (rr.removeFromLeft (70)); s.setBounds (rr);
        };
        row (rootLabel, rootSlider); row (tempoLabel, tempoSlider); row (tolLabel, tolSlider);
        strip.removeFromLeft (12);
        auto tg = strip;
        guideBtn.setBounds (tg.removeFromTop (24)); octaveBtn.setBounds (tg.removeFromTop (24));
        loopBtn.setBounds (tg.removeFromTop (24));
        auto gv = tg.removeFromTop (24);
        guideVolLabel.setBounds (gv.removeFromLeft (62)); guideVolSlider.setBounds (gv);
    }
    r.removeFromTop (8);
    rangeArea = r.removeFromLeft (440);
    r.removeFromLeft (12);
    techArea = r;
    // technique controls live inside the technique card
    auto t = techArea.reduced (12, 0);
    t.removeFromTop (150);
    auto a = t.removeFromTop (24);
    trimLabel.setBounds (a.removeFromLeft (70)); trimSlider.setBounds (a.removeFromLeft (200));
    monitorBtn.setBounds (a.reduced (8, 0));
    auto b = t.removeFromTop (24);
    gateLabel.setBounds (b.removeFromLeft (70)); gateSlider.setBounds (b.removeFromLeft (200));
    rangeLabel.setBounds (b.removeFromLeft (80).translated (8, 0)); rangeBox.setBounds (b.reduced (4, 0).translated (4, 0));
    // range card buttons
    auto rb = rangeArea.reduced (12, 0).removeFromBottom (30).translated (0, -4);
    resetRangeBtn.setBounds (rb.removeFromLeft (130));
}

float VocalCoachEditor::semiToY (float semi, juce::Rectangle<float> r) const
{
    return r.getBottom() - (semi - viewLo) / (viewHi - viewLo) * r.getHeight();
}

void VocalCoachEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (accent); g.setFont (juce::FontOptions (22.f, juce::Font::bold));
    g.drawText ("Vocal Coach", 12, 12, 170, 30, juce::Justification::centredLeft);
    drawRoll (g, rollArea); drawTuner (g, tunerArea); drawScore (g, scoreArea);
    drawRange (g, rangeArea); drawTechnique (g, techArea);
}

void VocalCoachEditor::drawRoll (juce::Graphics& g, juce::Rectangle<int> area)
{
    card (g, area, "Pitch");
    auto r = area.reduced (12, 0).withTrimmedTop (26).withTrimmedBottom (10).toFloat();
    r.removeFromLeft (30);
    constexpr int view = 400;                                  // 8 seconds
    const int head = proc.core.histHead.load();
    std::array<float, view> sung {}, targ {};
    float lo = 1e9f, hi = -1e9f;
    for (int i = 0; i < view; ++i) {
        const int idx = (head - view + i + 2 * vc::CoachCore::HistN) % vc::CoachCore::HistN;
        sung[(size_t) i] = proc.core.histSung[(size_t) idx].load();
        targ[(size_t) i] = proc.core.histTarget[(size_t) idx].load();
        for (float v : { sung[(size_t) i], targ[(size_t) i] }) if (v > 1.f) { lo = juce::jmin (lo, v); hi = juce::jmax (hi, v); }
    }
    const int mode = juce::roundToInt (proc.apvts.getRawParameterValue ("mode")->load());
    if (mode == 0) {                                           // keep the whole exercise in view
        const auto& ex = vc::exercises()[(size_t) juce::jlimit (0, vc::numExercises() - 1, juce::roundToInt (proc.apvts.getRawParameterValue ("exercise")->load()))];
        const float root = proc.apvts.getRawParameterValue ("root")->load();
        lo = juce::jmin (lo, root + (float) ex.minSemi); hi = juce::jmax (hi, root + (float) ex.maxSemi);
    }
    if (lo > hi) { lo = 52.f; hi = 67.f; }
    float wantLo = lo - 2.f, wantHi = hi + 2.f;
    if (wantHi - wantLo < 14.f) { const float c = 0.5f * (wantLo + wantHi); wantLo = c - 7.f; wantHi = c + 7.f; }
    viewLo += 0.15f * (wantLo - viewLo); viewHi += 0.15f * (wantHi - viewHi);

    g.saveState(); g.reduceClipRegion (area.reduced (2, 24));
    for (int n = (int) std::floor (viewLo); n <= (int) std::ceil (viewHi); ++n) {
        const float y = semiToY ((float) n, r);
        const bool white = vc::noteName (n)[1] == 0;
        g.setColour (white ? panelEdge.brighter (0.15f) : panelEdge.withAlpha (0.45f));
        g.drawHorizontalLine ((int) y, r.getX(), r.getRight());
        if (white) { g.setColour (dim); g.setFont (juce::FontOptions (10.f)); g.drawText (noteText (n), (int) r.getX() - 32, (int) y - 7, 30, 14, juce::Justification::centredRight); }
    }
    const float px = r.getWidth() / (float) view;
    const float barH = juce::jmax (6.f, r.getHeight() / (viewHi - viewLo) * 0.8f);
    // target bars: runs of equal target
    for (int i = 0; i < view;) {
        if (targ[(size_t) i] < 0.f) { ++i; continue; }
        int j = i; while (j + 1 < view && std::abs (targ[(size_t) j + 1] - targ[(size_t) i]) < 0.01f) ++j;
        const float y = semiToY (targ[(size_t) i], r);
        g.setColour (accent.withAlpha (0.28f));
        g.fillRoundedRectangle (r.getX() + i * px, y - barH * 0.5f, (float) (j - i + 1) * px, barH, 3.f);
        g.setColour (accent.withAlpha (0.7f));
        g.drawRoundedRectangle (r.getX() + i * px, y - barH * 0.5f, (float) (j - i + 1) * px, barH, 3.f, 1.f);
        i = j + 1;
    }
    // sung pitch
    const float tol = proc.apvts.getRawParameterValue ("tolerance")->load();
    const bool oct = proc.apvts.getRawParameterValue ("octave")->load() > 0.5f;
    juce::Path path; bool pen = false; juce::Colour lastCol = sungCol; float lastY = 0.f;
    auto flush = [&] { if (pen) { g.setColour (lastCol); g.strokePath (path, juce::PathStrokeType (3.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded)); } path.clear(); pen = false; };
    for (int i = 0; i < view; ++i) {
        const float s = sung[(size_t) i];
        if (s < 1.f) { flush(); continue; }
        float draw = s;
        if (targ[(size_t) i] >= 0.f && oct) draw = targ[(size_t) i] + vc::pitchError (s, targ[(size_t) i], true);   // fold to the target's octave
        juce::Colour c = sungCol;
        if (targ[(size_t) i] >= 0.f) {
            const float e = std::abs (vc::pitchError (s, targ[(size_t) i], oct)) * 100.f;
            c = e <= tol ? good : e <= tol * 2.f ? warn : bad;
        }
        const float x = r.getX() + i * px, y = semiToY (draw, r);
        if (pen && (c != lastCol || std::abs (y - lastY) > r.getHeight() * 0.3f)) flush();
        if (! pen) { path.startNewSubPath (x, y); pen = true; } else path.lineTo (x, y);
        lastCol = c; lastY = y;
    }
    flush();
    g.restoreState();
    g.setColour (accent.withAlpha (0.5f)); g.drawVerticalLine ((int) r.getRight() - 1, r.getY(), r.getBottom());

    const int ph = proc.core.phase.load();
    if (ph == vc::Sequencer::CountIn) {
        g.setColour (text.withAlpha (0.9f)); g.setFont (juce::FontOptions (54.f, juce::Font::bold));
        g.drawText (juce::String (proc.core.countIn.load()), area, juce::Justification::centred);
    } else if (ph == vc::Sequencer::Idle && mode == 0 && ! showResult) {
        g.setColour (dim); g.setFont (juce::FontOptions (14.f));
        g.drawText ("Press Start (or Space). A count-in, then sing along with the guide tone.", area.withTrimmedTop (30), juce::Justification::centred);
    }
}

void VocalCoachEditor::drawTuner (juce::Graphics& g, juce::Rectangle<int> area)
{
    card (g, area, "Tuner");
    const float sung = proc.core.sungMidi.load(), target = proc.core.targetMidi.load(), cents = proc.core.cents.load();
    const int mode = juce::roundToInt (proc.apvts.getRawParameterValue ("mode")->load());
    const float tol = proc.apvts.getRawParameterValue ("tolerance")->load();
    auto r = area.reduced (14, 0).withTrimmedTop (24);
    const bool voiced = sung > 1.f;
    g.setColour (voiced ? text : dim); g.setFont (juce::FontOptions (44.f, juce::Font::bold));
    g.drawText (voiced ? noteText ((int) std::lround (sung)) : "--", r.removeFromLeft (110), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (13.f)); g.setColour (dim);
    auto info = r.removeFromTop (34);
    if (mode != 2 && target >= 0.f) g.drawText ("Target " + noteText ((int) std::lround (target)), info, juce::Justification::centredLeft);
    else if (mode == 2) g.drawText ("Free: nearest note", info, juce::Justification::centredLeft);
    // cents meter -50..+50
    auto m = r.removeFromTop (22).reduced (0, 4).toFloat();
    g.setColour (panelEdge); g.fillRoundedRectangle (m, 4.f);
    const float tolw = juce::jlimit (0.f, 1.f, tol / 50.f) * m.getWidth() * 0.5f;
    g.setColour (good.withAlpha (0.25f)); g.fillRect (m.getCentreX() - tolw, m.getY(), tolw * 2.f, m.getHeight());
    g.setColour (dim); g.drawVerticalLine ((int) m.getCentreX(), m.getY(), m.getBottom());
    if (voiced && (mode == 2 || target >= 0.f)) {
        const float x = m.getCentreX() + juce::jlimit (-50.f, 50.f, cents) / 50.f * m.getWidth() * 0.5f;
        g.setColour (std::abs (cents) <= (mode == 2 ? 10.f : tol) ? good : std::abs (cents) <= tol * 2.f ? warn : bad);
        g.fillRoundedRectangle (x - 3.f, m.getY() - 2.f, 6.f, m.getHeight() + 4.f, 2.f);
    }
    g.setColour (dim); g.setFont (juce::FontOptions (11.f));
    g.drawText ("flat", m.toNearestInt().translated (0, 20).withHeight (14), juce::Justification::centredLeft);
    g.drawText ("sharp", m.toNearestInt().translated (0, 20).withHeight (14), juce::Justification::centredRight);
    if (voiced && (mode == 2 || target >= 0.f))
        g.drawText (juce::String (juce::roundToInt (cents)) + " cents", m.toNearestInt().translated (0, 20).withHeight (14), juce::Justification::centred);
}

void VocalCoachEditor::drawScore (juce::Graphics& g, juce::Rectangle<int> area)
{
    card (g, area, "Score");
    auto r = area.reduced (14, 0).withTrimmedTop (26);
    const int mode = juce::roundToInt (proc.apvts.getRawParameterValue ("mode")->load());
    const int ex = juce::roundToInt (proc.apvts.getRawParameterValue ("exercise")->load());
    const float acc = proc.core.accuracy.load(); const int frames = proc.core.scoredFrames.load();
    const int stars = vc::starsFor (acc, frames);
    g.setColour (frames > 0 ? text : dim); g.setFont (juce::FontOptions (34.f, juce::Font::bold));
    auto top = r.removeFromTop (40);
    g.drawText (frames > 0 ? juce::String (juce::roundToInt (acc * 100.f)) + "%" : "--", top.removeFromLeft (100), juce::Justification::centredLeft);
    for (int i = 0; i < 3; ++i) {
        juce::Path s; s.addStar ({ (float) top.getX() + 14.f + i * 26.f, (float) top.getCentreY() }, 5, 5.f, 12.f);
        g.setColour (i < stars ? warn : panelEdge); g.fillPath (s);
    }
    g.setFont (juce::FontOptions (12.f)); g.setColour (dim);
    if (mode == 0) {
        const float best = proc.bestFor (ex); const int runs = proc.runsFor (ex);
        g.drawText (runs > 0 ? "Best " + juce::String (juce::roundToInt (best * 100.f)) + "% | " + juce::String (runs) + " runs" : "No runs yet on this exercise",
                    r.removeFromTop (16), juce::Justification::centredLeft);
        const float pr = proc.core.progress.load();
        auto bar = r.removeFromTop (10).reduced (0, 2).toFloat();
        g.setColour (panelEdge); g.fillRoundedRectangle (bar, 3.f);
        if (pr > 0.f) { g.setColour (accent); g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * pr), 3.f); }
    } else g.drawText (mode == 1 ? "Play a MIDI melody and sing it" : "Sing any note to see it here", r.removeFromTop (16), juce::Justification::centredLeft);
    r.removeFromTop (6);
    g.setColour (text); g.setFont (juce::FontOptions (12.f));
    juce::String tip = showResult && mode == 0 ? juce::String (vc::coachTip (proc.lastRun())) : juce::String (mode == 0 ? vc::exercises()[(size_t) juce::jlimit (0, vc::numExercises() - 1, ex)].tip
                                                                         : (mode == 1 ? "Held MIDI notes become the target." : "Your range is measured while you sing."));
    if (mode == 1 && frames >= 60)
        tip = vc::coachTip (vc::ScoreSummary { frames, acc, proc.core.bias.load(), proc.core.wobble.load(), proc.core.voicedFrac.load() });
    g.drawFittedText (tip, r, juce::Justification::topLeft, 4);
}

void VocalCoachEditor::drawRange (juce::Graphics& g, juce::Rectangle<int> area)
{
    card (g, area, "Range finder");
    auto r = area.reduced (14, 0).withTrimmedTop (26);
    const int lo = proc.core.rangeLow.load(), hi = proc.core.rangeHigh.load(), cl = proc.core.comfLow.load(), ch = proc.core.comfHigh.load();
    // keyboard strip C2..C6
    auto kb = r.removeFromTop (46).toFloat();
    const int first = 36, last = 84;
    const float kw = kb.getWidth() / (float) (last - first + 1);
    for (int n = first; n <= last; ++n) {
        const bool black = juce::String (vc::noteName (n)).contains ("#");
        auto k = juce::Rectangle<float> (kb.getX() + (n - first) * kw, kb.getY(), kw, kb.getHeight());
        juce::Colour c = black ? juce::Colour (0xff10121a) : juce::Colour (0xffcfd3de);
        if (hi > 0 && n >= lo && n <= hi) c = n >= cl && n <= ch ? accent : accent.withAlpha (0.45f).overlaidWith (black ? juce::Colour (0xff10121a).withAlpha (0.4f) : juce::Colour (0x00000000));
        g.setColour (c); g.fillRect (k.reduced (0.5f, 0));
        if (n % 12 == 0) { g.setColour (juce::Colours::black.withAlpha (0.7f)); g.setFont (juce::FontOptions (9.f)); g.drawText (noteText (n), k.toNearestInt().withTrimmedLeft (-4).removeFromBottom (12), juce::Justification::centredLeft); }
    }
    r.removeFromTop (6);
    g.setColour (text); g.setFont (juce::FontOptions (13.f));
    if (hi > 0) {
        g.drawText ("Range  " + noteText (lo) + " to " + noteText (hi) + " | comfortable  " + noteText (cl) + " to " + noteText (ch), r.removeFromTop (18), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (16.f, juce::Font::bold)); g.setColour (accent);
        g.drawText (juce::String (vc::RangeFinder::voiceName (proc.core.voiceType.load())), r.removeFromTop (24), juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (12.f)); g.setColour (dim);
        g.drawFittedText ("Use 'Fit exercise to my range' to move the Root so warm-ups sit in your comfortable notes.", r.removeFromTop (34), juce::Justification::topLeft, 2);
    } else {
        g.setColour (dim);
        g.drawFittedText ("Sing your lowest comfortable note and hold it for a second, then your highest. Glides and quick squeaks are ignored, so slide freely. Works in every mode.", r.removeFromTop (60), juce::Justification::topLeft, 4);
    }
}

void VocalCoachEditor::drawTechnique (juce::Graphics& g, juce::Rectangle<int> area)
{
    card (g, area, "Mic technique");
    auto r = area.reduced (14, 0).withTrimmedTop (26);
    const uint32_t mask = proc.core.tech.activeMask();
    constexpr int n = vc::TechniqueMonitor::NumAlerts;
    auto chips = r.removeFromTop (28);
    const int cw = chips.getWidth() / n;
    for (int i = 0; i < n; ++i) {
        auto c = chips.removeFromLeft (cw).reduced (2, 0).toFloat();
        const bool on = (mask >> i) & 1u;
        g.setColour (on ? (i == vc::TechniqueMonitor::Clip ? bad : warn) : panelEdge); g.fillRoundedRectangle (c, 5.f);
        g.setColour (on ? juce::Colours::black : dim); g.setFont (juce::FontOptions (11.f, juce::Font::bold));
        g.drawFittedText (vc::TechniqueMonitor::name (i), c.toNearestInt(), juce::Justification::centred, 1);
    }
    r.removeFromTop (6);
    // level meter with the noise floor
    auto m = r.removeFromTop (14).toFloat();
    g.setColour (panelEdge); g.fillRoundedRectangle (m, 3.f);
    auto dbx = [&m] (float db) { return m.getX() + juce::jlimit (0.f, 1.f, (db + 60.f) / 60.f) * m.getWidth(); };
    const float rms = proc.core.tech.rmsDb();
    g.setColour (rms > -6.f ? bad : rms > -40.f ? good : warn); g.fillRoundedRectangle (m.withRight (dbx (rms)), 3.f);
    g.setColour (text); g.fillRect (dbx (meterPeak) - 1.f, m.getY(), 2.f, m.getHeight());
    const float fl = proc.core.tech.noiseFloorDb();
    if (fl > -110.f) { g.setColour (dim); g.drawVerticalLine ((int) dbx (fl), m.getY() - 2.f, m.getBottom() + 2.f); }
    g.setColour (dim); g.setFont (juce::FontOptions (10.f));
    g.drawText ("-60 dB | white tick = peak, grey tick = room noise floor | 0 dB", r.removeFromTop (14), juce::Justification::centredLeft);
    r.removeFromTop (4);
    // advice for the first two active alerts
    g.setFont (juce::FontOptions (12.f));
    int shown = 0;
    auto adv = r.removeFromTop (56);
    for (int i = 0; i < n && shown < 2; ++i) {
        if (! ((mask >> i) & 1u)) continue;
        g.setColour (i == vc::TechniqueMonitor::Clip ? bad : warn);
        g.drawFittedText (juce::String (vc::TechniqueMonitor::name (i)) + ": " + vc::TechniqueMonitor::advice (i), adv.removeFromTop (28), juce::Justification::topLeft, 2);
        ++shown;
    }
    if (shown == 0) { g.setColour (good); g.drawText ("Technique looks good. Sing a phrase to check.", adv.removeFromTop (20), juce::Justification::centredLeft); }
}
