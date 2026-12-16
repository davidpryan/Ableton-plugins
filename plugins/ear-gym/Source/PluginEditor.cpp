#include "PluginEditor.h"

namespace
{
const juce::Colour bg (0xff10151c), panel (0xff18202b), accent (0xff2ec4b6), good (0xff3ddc84), bad (0xffff5c5c), dim (0xff8b98a8), text (0xffe8eef5);
}

EarGymEditor::EarGymEditor (EarGymProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setSize (760, 520);
    setWantsKeyboardFocus (true);

    for (int i = 0; i < eargym::NumExercises; ++i)
    {
        auto& t = tabs[(size_t) i];
        t.setButtonText (eargym::exerciseName (i)); t.setClickingTogglesState (false);
        t.setColour (juce::TextButton::buttonOnColourId, accent); t.setColour (juce::TextButton::textColourOnId, bg);
        t.onClick = [this, i] { setExercise (i); };
        addAndMakeVisible (t);
    }
    for (size_t i = 0; i < answers.size(); ++i)
    {
        auto& b = answers[i];
        b.onClick = [this, i]
        {
            if ((int) i >= numAnswers) return;
            proc.submit (answerValues[i]); refreshAnswerButtons(); repaint();
        };
        addChildComponent (b);
    }

    playBtn.onClick = [this] { proc.playQuestion(); };
    refBtn.onClick = [this] { proc.playReference(); };
    nextBtn.onClick = [this] { proc.newQuestion(); refreshAnswerButtons(); repaint(); };
    stopBtn.onClick = [this] { proc.stopPlayback(); };
    resetBtn.onClick = [this]
    {
        if (resetArmed > 0) { proc.resetProgress(); resetArmed = 0; resetBtn.setButtonText ("Reset progress"); refreshAnswerButtons(); }
        else { resetArmed = 60; resetBtn.setButtonText ("Click again to confirm"); }
    };
    for (auto* b : { &playBtn, &refBtn, &nextBtn, &stopBtn, &resetBtn, &prev, &next }) { b->setWantsKeyboardFocus (false); addAndMakeVisible (*b); }
    playBtn.setColour (juce::TextButton::buttonColourId, accent.darker (0.4f));

    auto& presets = eargym::factoryPresets();
    for (size_t i = 0; i < presets.size(); ++i) presetBox.addItem (juce::String (presets[i].category) + "  |  " + presets[i].name, (int) i + 1);
    presetBox.setSelectedId (proc.currentPreset + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.applyFactory (presetBox.getSelectedId() - 1); proc.newQuestion(); refreshAnswerButtons(); };
    addAndMakeVisible (presetBox);
    prev.onClick = [this] { stepPreset (-1); }; next.onClick = [this] { stepPreset (1); };

    sourceBox.addItemList ({ "Built-in", "Input Audio" }, 1); dirBox.addItemList ({ "Ascending", "Descending", "Harmonic", "Random" }, 1);
    srcAtt = std::make_unique<CA> (proc.apvts, "source", sourceBox); dirAtt = std::make_unique<CA> (proc.apvts, "direction", dirBox);
    autoAtt = std::make_unique<BA> (proc.apvts, "auto", autoLevelBtn); autoplayAtt = std::make_unique<BA> (proc.apvts, "autoplay", autoplayBtn);
    for (auto* s : { &levelSlider, &volumeSlider })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal); s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 52, 20);
        s->setColour (juce::Slider::trackColourId, accent); s->setColour (juce::Slider::thumbColourId, text);
    }
    levelAtt = std::make_unique<SA> (proc.apvts, "level", levelSlider); volAtt = std::make_unique<SA> (proc.apvts, "volume", volumeSlider);
    for (auto* l : { &levelLabel, &volLabel, &srcLabel, &dirLabel }) { l->setColour (juce::Label::textColourId, dim); l->setFont (juce::FontOptions (13.f)); addAndMakeVisible (*l); }
    for (auto* c : { (juce::Component*) &presetBox, (juce::Component*) &sourceBox, (juce::Component*) &dirBox, (juce::Component*) &autoLevelBtn,
                     (juce::Component*) &autoplayBtn, (juce::Component*) &levelSlider, (juce::Component*) &volumeSlider })
    { c->setWantsKeyboardFocus (false); addAndMakeVisible (*c); }

    proc.ensureQuestion();
    refreshAnswerButtons();
    startTimerHz (20);
}

void EarGymEditor::setExercise (int ex)
{
    if (auto* p = proc.apvts.getParameter ("exercise")) p->setValueNotifyingHost (p->convertTo0to1 ((float) ex));
    proc.newQuestion(); refreshAnswerButtons(); repaint();
}

void EarGymEditor::stepPreset (int d)
{
    const int n = proc.getNumPrograms();
    proc.applyFactory ((proc.currentPreset + d + n) % n);
    presetBox.setSelectedId (proc.currentPreset + 1, juce::dontSendNotification);
    proc.newQuestion(); refreshAnswerButtons();
}

void EarGymEditor::refreshAnswerButtons()
{
    const auto& q = proc.question();
    shownEx = proc.exercise(); shownLevel = proc.effectiveLevel();
    auto ch = eargym::activeChoices (shownEx, shownLevel);
    numAnswers = (int) ch.size();
    for (size_t i = 0; i < answers.size(); ++i)
    {
        auto& b = answers[i];
        if ((int) i >= numAnswers) { b.setVisible (false); continue; }
        answerValues[i] = ch[i];
        b.setButtonText (eargym::choiceLabel (shownEx, ch[i]));
        juce::Colour c = panel.brighter (0.15f);
        if (proc.answered)
        {
            if (ch[i] == q.answer) c = good.darker (0.3f);
            else if (ch[i] == proc.lastPicked) c = bad.darker (0.3f);
        }
        b.setColour (juce::TextButton::buttonColourId, c);
        b.setVisible (true);
    }
    for (int i = 0; i < eargym::NumExercises; ++i) tabs[(size_t) i].setToggleState (i == shownEx, juce::dontSendNotification);
    const bool loop = eargym::isLoopExercise (shownEx);
    playBtn.setButtonText (loop ? "B: Question" : "Play"); refBtn.setButtonText (loop ? "A: Reference" : (shownEx == eargym::Timing ? "Perfect timing" : "Root note"));
    dirBox.setEnabled (shownEx == eargym::Intervals);
    sourceBox.setEnabled (loop);
    levelSlider.setEnabled (! proc.autoLevel());
    resized();
}

bool EarGymEditor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::spaceKey) { proc.playQuestion(); return true; }
    if (k == juce::KeyPress::returnKey) { proc.newQuestion(); refreshAnswerButtons(); repaint(); return true; }
    if (k.getTextCharacter() == 'r' || k.getTextCharacter() == 'R') { proc.playReference(); return true; }
    if (k.getTextCharacter() >= '1' && k.getTextCharacter() <= '9')
    {
        const int i = k.getTextCharacter() - '1';
        if (i < numAnswers) { proc.submit (answerValues[(size_t) i]); refreshAnswerButtons(); repaint(); return true; }
    }
    return false;
}

void EarGymEditor::timerCallback()
{
    proc.ensureQuestion();
    if (proc.exercise() != shownEx || proc.effectiveLevel() != shownLevel || proc.autoLevel() == levelSlider.isEnabled()) refreshAnswerButtons();
    if (proc.currentPreset != lastPreset) { lastPreset = proc.currentPreset; presetBox.setSelectedId (proc.currentPreset + 1, juce::dontSendNotification); }
    if (resetArmed > 0 && --resetArmed == 0) resetBtn.setButtonText ("Reset progress");
    meter = juce::jmax (meter * 0.85f, proc.outLevel.load());
    repaint();
}

void EarGymEditor::resized()
{
    auto r = getLocalBounds().reduced (14);
    auto top = r.removeFromTop (30);
    next.setBounds (top.removeFromRight (30).reduced (1)); prev.setBounds (top.removeFromRight (30).reduced (1));
    presetBox.setBounds (top.removeFromRight (300).reduced (1));
    r.removeFromTop (8);
    auto tabRow = r.removeFromTop (30); const int tw = tabRow.getWidth() / eargym::NumExercises;
    for (auto& t : tabs) t.setBounds (tabRow.removeFromLeft (tw).reduced (2, 0));
    r.removeFromTop (10);

    auto left = r.removeFromLeft (r.getWidth() * 62 / 100); r.removeFromLeft (12);
    cardArea = left.removeFromTop (60);
    auto ctl = left.removeFromTop (40); left.removeFromTop (8);
    const int w = ctl.getWidth() / 4;
    playBtn.setBounds (ctl.removeFromLeft (w).reduced (3)); refBtn.setBounds (ctl.removeFromLeft (w).reduced (3));
    nextBtn.setBounds (ctl.removeFromLeft (w).reduced (3)); stopBtn.setBounds (ctl.reduced (3));
    statusArea = left.removeFromTop (32); left.removeFromTop (4);
    const int cols = numAnswers > 9 ? 4 : 3, rows = juce::jmax (1, (numAnswers + cols - 1) / cols);
    const int bh = juce::jmin (52, left.getHeight() / rows), bw = left.getWidth() / cols;
    for (int i = 0; i < 12; ++i) answers[(size_t) i].setBounds (left.getX() + (i % cols) * bw + 3, left.getY() + (i / cols) * bh + 3, bw - 6, bh - 6);

    statsArea = r.removeFromTop (190);
    r.removeFromTop (8);
    auto row = [&r] (int h) { auto a = r.removeFromTop (h); r.removeFromTop (4); return a; };
    auto a = row (24); levelLabel.setBounds (a.removeFromLeft (60)); levelSlider.setBounds (a);
    a = row (24); volLabel.setBounds (a.removeFromLeft (60)); volumeSlider.setBounds (a);
    a = row (24); srcLabel.setBounds (a.removeFromLeft (60)); sourceBox.setBounds (a);
    a = row (24); dirLabel.setBounds (a.removeFromLeft (60)); dirBox.setBounds (a);
    a = row (24); autoLevelBtn.setBounds (a.removeFromLeft (a.getWidth() / 2)); autoplayBtn.setBounds (a);
    resetBtn.setBounds (row (26));
}

void EarGymEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    g.setColour (accent); g.setFont (juce::FontOptions (22.f, juce::Font::bold));
    g.drawText ("EAR GYM", 14, 12, 160, 30, juce::Justification::centredLeft);

    // prompt card
    auto& q = proc.question();
    g.setColour (panel); g.fillRoundedRectangle (cardArea.toFloat(), 8.f);
    g.setColour (text); g.setFont (juce::FontOptions (17.f, juce::Font::bold));
    g.drawFittedText (eargym::exercisePrompt (shownEx), cardArea.reduced (12, 6).removeFromTop (30), juce::Justification::centredLeft, 2);
    g.setColour (dim); g.setFont (juce::FontOptions (12.f));
    g.drawText ("Level " + juce::String (shownLevel) + " of " + juce::String (eargym::MaxLevel) + (proc.autoLevel() ? " (auto)" : "")
                + "   |   Space: play   R: reference   Enter: next   1-9: answer",
                cardArea.reduced (12, 6).removeFromBottom (18), juce::Justification::centredLeft);

    // status
    g.setColour (! proc.answered ? dim : proc.lastCorrect ? good : bad); g.setFont (juce::FontOptions (16.f, juce::Font::bold));
    g.drawFittedText (proc.statusText, statusArea, juce::Justification::centredLeft, 1);
    juce::ignoreUnused (q);

    // output meter beside status
    auto m = statusArea.removeFromRight (80).withSizeKeepingCentre (80, 8).toFloat();
    g.setColour (panel); g.fillRoundedRectangle (m, 3.f);
    g.setColour (accent); g.fillRoundedRectangle (m.withWidth (m.getWidth() * juce::jlimit (0.f, 1.f, meter)), 3.f);

    // progress panel
    g.setColour (panel); g.fillRoundedRectangle (statsArea.toFloat(), 8.f);
    auto s = statsArea.reduced (12, 8);
    g.setColour (text); g.setFont (juce::FontOptions (14.f, juce::Font::bold)); g.drawText ("Progress", s.removeFromTop (20), juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (12.f));
    for (int ex = 0; ex < eargym::NumExercises; ++ex)
    {
        auto row = s.removeFromTop (22); const auto& st = proc.trainer.stats[(size_t) ex];
        g.setColour (ex == shownEx ? text : dim);
        g.drawText (eargym::exerciseName (ex), row.removeFromLeft (92), juce::Justification::centredLeft);
        auto bar = row.removeFromLeft (80).withSizeKeepingCentre (80, 8).toFloat();
        g.setColour (bg); g.fillRoundedRectangle (bar, 3.f);
        g.setColour (st.accuracy() >= 0.8 ? good : st.accuracy() >= 0.5 ? accent : bad);
        g.fillRoundedRectangle (bar.withWidth (bar.getWidth() * (float) st.accuracy()), 3.f);
        g.setColour (ex == shownEx ? text : dim);
        g.drawText (st.attempts ? juce::String (juce::roundToInt (st.accuracy() * 100.0)) + "%  " + juce::String (st.correct) + "/" + juce::String (st.attempts)
                                 + "  L" + juce::String (st.level) + "  best " + juce::String (st.best) : "no attempts yet",
                    row.reduced (6, 0), juce::Justification::centredLeft);
    }
    // weak spots for the current exercise
    const auto& st = proc.trainer.stats[(size_t) juce::jmax (0, shownEx)];
    struct W { int v; double acc; int n; }; std::vector<W> w;
    for (int v = 0; v < 16; ++v) if (st.tot[(size_t) v] >= 3) w.push_back ({ v, (double) st.ok[(size_t) v] / st.tot[(size_t) v], st.tot[(size_t) v] });
    std::sort (w.begin(), w.end(), [] (const W& a, const W& b) { return a.acc < b.acc; });
    juce::String weak;
    for (size_t i = 0; i < w.size() && i < 3; ++i)
        if (w[i].acc < 0.8) weak << (weak.isEmpty() ? "" : ",  ") << eargym::choiceLabel (shownEx, w[i].v) << " " << juce::roundToInt (w[i].acc * 100.0) << "%";
    g.setColour (dim);
    g.drawFittedText ("Weak spots: " + (weak.isEmpty() ? juce::String ("none yet") : weak), s.removeFromBottom (22), juce::Justification::centredLeft, 1);
}
