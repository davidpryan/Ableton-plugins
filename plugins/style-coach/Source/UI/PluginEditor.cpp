#include "PluginEditor.h"

using namespace sc::ui;

namespace
{
constexpr int kW = 1120, kH = 740, kRightW = 340;
}

StyleCoachEditor::StyleCoachEditor (StyleCoachProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    setLookAndFeel (&lnf);
    setSize (kW, kH);

    // ---- presets
    addAndMakeVisible (presetBox);
    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id <= 0) return;
        if (id == 1) proc.presets.applyInit();
        else if (id >= 1000 && id - 1000 < (int) proc.presets.user().size()) proc.presets.apply (proc.presets.user()[(size_t) (id - 1000)]);
        else if (id >= 2 && id - 2 < (int) proc.presets.factory().size()) proc.presets.apply (proc.presets.factory()[(size_t) (id - 2)]);
        showTop3 = false;
        refreshTips (true);
    };
    for (auto* b : { &prevBtn, &nextBtn, &saveBtn, &delBtn, &resetBtn, &bypassBtn }) addAndMakeVisible (b);
    auto step = [this] (int d)
    {
        juce::Array<int> ids;
        for (int i = 0; i < presetBox.getNumItems(); ++i) ids.add (presetBox.getItemId (i));
        if (ids.isEmpty()) return;
        int idx = ids.indexOf (presetBox.getSelectedId());
        idx = (idx < 0 ? 0 : (idx + d + ids.size()) % ids.size());
        presetBox.setSelectedId (ids[idx]);
    };
    prevBtn.onClick = [step] { step (-1); };
    nextBtn.onClick = [step] { step (1); };
    saveBtn.onClick = [this] { savePresetDialog(); };
    delBtn.onClick = [this]
    {
        if (proc.presets.deleteUser (proc.presets.currentName)) { proc.presets.currentName = "Init"; refreshPresetBox(); }
    };
    resetBtn.setTooltip ("Start the long-term analysis again (do this after big changes or when you move to another section).");
    resetBtn.onClick = [this] { proc.requestReset(); };
    bypassBtn.setClickingTogglesState (true);
    bypassAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, sc::kParamDefs[sc::pBypass].id, bypassBtn);
    refreshPresetBox();

    // ---- header combos
    setupCombo (targetBox, sc::pTarget, targetAtt);
    setupCombo (compareBox, sc::pCompareTo, compareAtt);
    setupCombo (stageBox, sc::pStage, stageAtt);
    setupCombo (goalBox, sc::pGoal, goalAtt);
    setupCombo (windowBox, sc::pWindow, windowAtt);
    setupCombo (listenBox, sc::pListen, listenAtt);
    targetBox.setTooltip ("The sound you're aiming for. Artist styles are hand-tuned starting points; build a custom target from real references on the References page.");
    compareBox.setTooltip ("Compare your mix with the target, or directly with the loaded reference track.");
    stageBox.setTooltip ("Mixing checks headroom and balance. Mastering also checks loudness goal, true peak and punch.");
    goalBox.setTooltip ("Loudness you're aiming for when mastering.");
    windowBox.setTooltip ("Long-term averages everything since Reset. Last 10 s follows the section you're playing.");
    listenBox.setTooltip ("Ear training: hear only the mono sum, the sides, or one frequency range. Affects what you hear, not the analysis.");

    // ---- tabs
    int tabIdx = 0;
    for (auto* b : { &toneTab, &levelsTab, &energyTab, &alertsTab, &refsTab, &aiTab })
    {
        addAndMakeVisible (b);
        b->setClickingTogglesState (true);
        b->setRadioGroupId (101);
        const Page pg = (Page) tabIdx++;
        b->onClick = [this, pg] { showPage (pg); };
    }

    // ---- tone
    addAndMakeVisible (spectrum);
    for (auto* b : { &fineBtn, &broadBtn, &diffBtn })
    {
        addAndMakeVisible (b);
        b->setClickingTogglesState (true);
        b->setRadioGroupId (102);
    }
    fineBtn.setToggleState (true, juce::dontSendNotification);
    fineBtn.onClick = [this] { spectrum.setMode (SpectrumView::Fine); };
    broadBtn.onClick = [this] { spectrum.setMode (SpectrumView::Broad); };
    diffBtn.onClick = [this] { spectrum.setMode (SpectrumView::Difference); };
    fineBtn.setTooltip ("Third-octave spectrum with the target range shaded. Hover for exact numbers.");
    broadBtn.setTooltip ("Four broad bands: how far each is from the target.");
    diffBtn.setTooltip ("Your mix minus the target, per band. Green is inside the target range.");

    // ---- levels
    addAndMakeVisible (loudness);
    addAndMakeVisible (width);

    // ---- energy map and alerts
    addAndMakeVisible (energy);
    addAndMakeVisible (alertsView);
    setupCombo (templateBox, sc::pTemplate, templateAtt);
    templateBox.setTooltip ("The usual energy shape of a song in this genre, drawn behind your curve. Follow target picks the template that goes with the Target.");
    addAndMakeVisible (energyNotes);
    energyNotes.setFont (font (12.f));
    energyNotes.setColour (juce::Label::textColourId, text);
    energyNotes.setJustificationType (juce::Justification::topLeft);

    // ---- references
    for (int i = 0; i < 4; ++i)
    {
        addAndMakeVisible (slotBtns[i]);
        slotBtns[i].setClickingTogglesState (true);
        slotBtns[i].setRadioGroupId (103);
        slotBtns[i].onClick = [this, i] { if (slotBtns[i].getToggleState()) { proc.setParam (sc::pRefSlot, (float) i); lastRefVersion = -1; } };
    }
    for (auto* b : { &loadBtn, &clearBtn, &buildTargetBtn, &saveTargetBtn, &loadTargetBtn }) addAndMakeVisible (b);
    loadBtn.onClick = [this] { loadReference(); };
    clearBtn.onClick = [this] { proc.references.clear (proc.param (sc::pRefSlot)); };
    buildTargetBtn.onClick = [this] { buildCustomTarget(); };
    saveTargetBtn.onClick = [this] { saveTarget(); };
    loadTargetBtn.onClick = [this] { loadTarget(); };
    buildTargetBtn.setTooltip ("Averages every loaded reference (their loop regions if set) into a custom target, then selects it.");
    for (auto* t : { &loopTgl, &followTgl, &matchTgl }) addAndMakeVisible (t);
    loopAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, sc::kParamDefs[sc::pLoop].id, loopTgl);
    followAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, sc::kParamDefs[sc::pFollow].id, followTgl);
    matchAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, sc::kParamDefs[sc::pLevelMatch].id, matchTgl);
    followTgl.setTooltip ("On: the reference only plays while Live is playing. Off: it keeps running so you can flip back and forth any time.");
    matchTgl.setTooltip ("Plays the reference at your mix's loudness, so you compare tone and punch rather than volume.");
    addAndMakeVisible (trimSlider);
    trimSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 20);
    trimAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, sc::kParamDefs[sc::pRefTrim].id, trimSlider);
    trimSlider.setTextValueSuffix (" dB");
    for (auto* l : { &refStatus, &refInfo, &customInfo, &refHelp })
    {
        addAndMakeVisible (l);
        l->setFont (font (12.f));
        l->setColour (juce::Label::textColourId, dim);
        l->setJustificationType (juce::Justification::topLeft);
    }
    refInfo.setColour (juce::Label::textColourId, text);
    refHelp.setText ("Drag on the waveform to set a loop region (for example the chorus), click to jump, double-click for the whole track. "
                     "Flip between Your Mix and Reference at the bottom right.", juce::dontSendNotification);
    addAndMakeVisible (waveform);
    waveform.onRegion = [this] (double a, double b) { proc.references.setRegion (proc.param (sc::pRefSlot), a, b); };
    waveform.onSeek = [this] (double s) { proc.seekReference (s); };

    // ---- AI
    addAndMakeVisible (aiInfo);
    aiInfo.setFont (font (12.f));
    aiInfo.setColour (juce::Label::textColourId, dim);
    aiInfo.setJustificationType (juce::Justification::topLeft);
    aiInfo.setText ("Ask Claude about your mix. It gets the numbers on these pages (loudness, spectrum vs target, width, the tips) but never your audio. "
                    "Uses your own Anthropic API key (billed to your account), stored only on this computer.", juce::dontSendNotification);
    for (auto* b : { &keyBtn, &newChatBtn, &sendBtn }) addAndMakeVisible (b);
    keyBtn.onClick = [this] { keyDialog(); };
    newChatBtn.onClick = [this] { proc.ai.clearConversation(); chatLog.clear(); };
    sendBtn.onClick = [this] { sendQuestion (input.getText()); };
    for (auto& b : quickBtns)
    {
        addAndMakeVisible (b);
        b.onClick = [this, &b] { sendQuestion (b.getButtonText()); };
    }
    addAndMakeVisible (chatLog);
    chatLog.setMultiLine (true, true);
    chatLog.setReadOnly (true);
    chatLog.setScrollbarsShown (true);
    chatLog.setCaretVisible (false);
    chatLog.setFont (font (13.f));
    chatLog.setColour (juce::TextEditor::backgroundColourId, panel);
    addAndMakeVisible (input);
    input.setTextToShowWhenEmpty ("Ask a question about your mix, then press Enter", dim);
    input.setFont (font (13.f));
    input.onReturnKey = [this] { sendQuestion (input.getText()); };

    // ---- coach panel
    addAndMakeVisible (scores);
    for (auto* b : { &wrongBtn, &allBtn }) addAndMakeVisible (b);
    wrongBtn.setColour (juce::TextButton::buttonColourId, mixCol.withAlpha (0.25f));
    wrongBtn.onClick = [this] { showTop3 = true; refreshTips (true); };
    allBtn.onClick = [this] { showTop3 = false; refreshTips (true); };
    addAndMakeVisible (tipsView);
    tipsView.setViewedComponent (&tipsList, false);
    tipsView.setScrollBarsShown (true, false);

    for (auto* b : { &mixBtn, &refBtn })
    {
        addAndMakeVisible (b);
        b->setClickingTogglesState (true);
        b->setRadioGroupId (104);
    }
    mixBtn.onClick = [this] { if (mixBtn.getToggleState()) proc.setParam (sc::pMonitor, 0); };
    refBtn.onClick = [this] { if (refBtn.getToggleState()) proc.setParam (sc::pMonitor, 1); };
    refBtn.setColour (juce::TextButton::buttonOnColourId, refCol.withAlpha (0.45f));

    toneTab.setToggleState (true, juce::dontSendNotification);
    showPage (TonePage);
    refreshTips (true);
    startTimerHz (15);
}

StyleCoachEditor::~StyleCoachEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void StyleCoachEditor::setupCombo (juce::ComboBox& box, int param, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>& att)
{
    addAndMakeVisible (box);
    box.addItemList (juce::StringArray::fromTokens (sc::kParamDefs[param].choices, "|", ""), 1);
    att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, sc::kParamDefs[param].id, box);
}

//==============================================================================
void StyleCoachEditor::refreshPresetBox()
{
    presetBox.clear (juce::dontSendNotification);
    presetBox.addItem ("Init", 1);
    for (auto& cat : proc.presets.categories())
    {
        presetBox.addSectionHeading (cat);
        for (size_t i = 0; i < proc.presets.factory().size(); ++i)
            if (proc.presets.factory()[i].category == cat) presetBox.addItem (proc.presets.factory()[i].name, 2 + (int) i);
    }
    if (! proc.presets.user().empty())
    {
        presetBox.addSectionHeading ("User");
        for (size_t i = 0; i < proc.presets.user().size(); ++i) presetBox.addItem (proc.presets.user()[i].name, 1000 + (int) i);
    }
    for (int i = 0; i < presetBox.getNumItems(); ++i)
        if (presetBox.getItemText (i) == proc.presets.currentName) { presetBox.setSelectedItemIndex (i, juce::dontSendNotification); break; }
}

void StyleCoachEditor::savePresetDialog()
{
    auto* w = new juce::AlertWindow ("Save preset", "Name your preset:", juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("name", proc.presets.currentName == "Init" ? juce::String ("My Check") : proc.presets.currentName);
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<StyleCoachEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (r == 1 && safe != nullptr)
        {
            safe->proc.presets.saveUser (w->getTextEditorContents ("name"), "User");
            safe->refreshPresetBox();
        }
    }), true);
}

void StyleCoachEditor::showPage (Page p)
{
    page = p;
    const bool tone = p == TonePage, lev = p == LevelsPage, refs = p == RefsPage, ai = p == AiPage, en = p == EnergyPage, al = p == AlertsPage;
    energy.setVisible (en); templateBox.setVisible (en); energyNotes.setVisible (en);
    alertsView.setVisible (al);
    if (en || al) lastEnergyVer = -1;
    for (juce::Component* c : std::initializer_list<juce::Component*> { &spectrum, &fineBtn, &broadBtn, &diffBtn }) c->setVisible (tone);
    loudness.setVisible (lev); width.setVisible (lev);
    for (auto& b : slotBtns) b.setVisible (refs);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &loadBtn, &clearBtn, &buildTargetBtn, &saveTargetBtn, &loadTargetBtn,
                                                                         &loopTgl, &followTgl, &matchTgl, &trimSlider, &refStatus, &refInfo,
                                                                         &customInfo, &refHelp, &waveform })
        c->setVisible (refs);
    for (juce::Component* c : std::initializer_list<juce::Component*> { &aiInfo, &keyBtn, &newChatBtn, &sendBtn, &chatLog, &input }) c->setVisible (ai);
    for (auto& b : quickBtns) b.setVisible (ai);
    if (refs) { lastRefVersion = -1; refreshReferencePage(); }
    resized();
    repaint();
}

//==============================================================================
void StyleCoachEditor::paint (juce::Graphics& g)
{
    g.fillAll (bg);
    auto r = getLocalBounds();
    auto header = r.removeFromTop (92);
    g.setColour (panel);
    g.fillRect (header);
    g.setColour (edge);
    g.drawHorizontalLine (header.getBottom() - 1, 0, (float) getWidth());

    g.setColour (text);
    g.setFont (font (20.f, true));
    g.drawText ("STYLE COACH", 16, 9, 200, 28, juce::Justification::centredLeft);

    if (page == EnergyPage)
    {
        g.setColour (dim);
        g.setFont (font (11.f));
        g.drawText ("GENRE TEMPLATE", templateBox.getX(), templateBox.getY() - 14, 140, 12, juce::Justification::centredLeft);
    }

    const char* labels[] = { "Target", "Compare to", "Stage", "Loudness goal", "Window", "Listen" };
    juce::ComboBox* boxes[] = { &targetBox, &compareBox, &stageBox, &goalBox, &windowBox, &listenBox };
    g.setFont (font (10.5f));
    for (int i = 0; i < 6; ++i)
        g.drawText (juce::String (labels[i]).toUpperCase(), boxes[i]->getX() + 2, boxes[i]->getY() - 13, boxes[i]->getWidth(), 12, juce::Justification::centredLeft);

    // coach panel frame
    auto right = getLocalBounds().withTrimmedTop (92).removeFromRight (kRightW).reduced (10);
    g.setColour (panel);
    g.fillRoundedRectangle (right.toFloat(), 8.f);

    if (page == RefsPage)
    {
        g.setColour (dim);
        g.setFont (font (11.f));
        g.drawText ("REFERENCE TRIM", trimSlider.getX(), trimSlider.getY() - 14, 120, 12, juce::Justification::centredLeft);
    }
    if (page == AiPage && ! sc::AiCoach::isNetworkAvailableInThisBuild())
    {
        g.setColour (warn);
        g.setFont (font (12.f));
        g.drawText ("This build has no HTTPS support: the AI coach works in the Windows and macOS builds.", chatLog.getBounds().translated (0, -18).withHeight (16), juce::Justification::centredLeft);
    }
}

void StyleCoachEditor::resized()
{
    auto r = getLocalBounds();
    auto header = r.removeFromTop (92);
    {
        auto row = header.removeFromTop (46).reduced (12, 9);
        row.removeFromLeft (240);
        bypassBtn.setBounds (row.removeFromRight (70));
        row.removeFromRight (6);
        resetBtn.setBounds (row.removeFromRight (70));
        prevBtn.setBounds (row.removeFromLeft (28));
        row.removeFromLeft (4);
        presetBox.setBounds (row.removeFromLeft (280));
        row.removeFromLeft (4);
        nextBtn.setBounds (row.removeFromLeft (28));
        row.removeFromLeft (8);
        saveBtn.setBounds (row.removeFromLeft (56));
        row.removeFromLeft (4);
        delBtn.setBounds (row.removeFromLeft (60));

        auto row2 = header.reduced (12, 0).withTrimmedTop (12).withTrimmedBottom (8);
        const int widths[] = { 280, 120, 120, 180, 120, 150 };
        juce::ComboBox* boxes[] = { &targetBox, &compareBox, &stageBox, &goalBox, &windowBox, &listenBox };
        for (int i = 0; i < 6; ++i) { boxes[i]->setBounds (row2.removeFromLeft (widths[i])); row2.removeFromLeft (10); }
    }

    // right: coach
    auto right = r.removeFromRight (kRightW).reduced (10).reduced (12, 10);
    {
        auto mon = right.removeFromBottom (40);
        mixBtn.setBounds (mon.removeFromLeft (mon.getWidth() / 2 - 3));
        mon.removeFromLeft (6);
        refBtn.setBounds (mon);
        right.removeFromBottom (8);
        scores.setBounds (right.removeFromTop (118));
        right.removeFromTop (6);
        auto btns = right.removeFromTop (32);
        allBtn.setBounds (btns.removeFromRight (80));
        btns.removeFromRight (6);
        wrongBtn.setBounds (btns);
        right.removeFromTop (8);
        tipsView.setBounds (right);
        tipsList.setSize (tipsView.getWidth() - tipsView.getScrollBarThickness(), tipsList.getHeight());
    }

    // left: pages
    auto left = r.reduced (12, 10);
    {
        auto tabs = left.removeFromTop (30);
        for (auto* b : { &toneTab, &levelsTab, &energyTab, &alertsTab, &refsTab, &aiTab }) { b->setBounds (tabs.removeFromLeft (118)); tabs.removeFromLeft (6); }
        left.removeFromTop (10);
    }

    // tone
    {
        auto t = left;
        auto bar = t.removeFromTop (28);
        for (auto* b : { &fineBtn, &broadBtn, &diffBtn }) { b->setBounds (bar.removeFromLeft (100)); bar.removeFromLeft (6); }
        t.removeFromTop (8);
        spectrum.setBounds (t);
    }
    // levels
    {
        auto l = left;
        loudness.setBounds (l.removeFromLeft (l.getWidth() / 2 + 20).withTrimmedRight (6));
        width.setBounds (l.withTrimmedLeft (6));
    }
    // energy map and alerts
    {
        auto e = left;
        auto top = e.removeFromTop (28).withTrimmedTop (0);
        e.removeFromTop (0);
        templateBox.setBounds (top.removeFromLeft (220).withTrimmedTop (0));
        e.removeFromTop (6);
        energyNotes.setBounds (e.removeFromBottom (150));
        e.removeFromBottom (6);
        energy.setBounds (e);
        alertsView.setBounds (left);
    }
    // references
    {
        auto f = left;
        auto row = f.removeFromTop (30);
        for (auto& b : slotBtns) { b.setBounds (row.removeFromLeft (44)); row.removeFromLeft (4); }
        row.removeFromLeft (8);
        loadBtn.setBounds (row.removeFromLeft (90));
        row.removeFromLeft (4);
        clearBtn.setBounds (row.removeFromLeft (70));
        row.removeFromLeft (10);
        refStatus.setBounds (row);
        f.removeFromTop (8);
        waveform.setBounds (f.removeFromTop (150));
        f.removeFromTop (6);
        refHelp.setBounds (f.removeFromTop (34));
        f.removeFromTop (6);
        auto opts = f.removeFromTop (28);
        loopTgl.setBounds (opts.removeFromLeft (130));
        followTgl.setBounds (opts.removeFromLeft (160));
        matchTgl.setBounds (opts.removeFromLeft (130));
        opts.removeFromLeft (10);
        f.removeFromTop (18);
        trimSlider.setBounds (f.removeFromTop (26).removeFromLeft (360));
        f.removeFromTop (10);
        refInfo.setBounds (f.removeFromTop (120));
        f.removeFromTop (6);
        auto tb = f.removeFromTop (30);
        buildTargetBtn.setBounds (tb.removeFromLeft (330));
        tb.removeFromLeft (6);
        saveTargetBtn.setBounds (tb.removeFromLeft (120));
        tb.removeFromLeft (6);
        loadTargetBtn.setBounds (tb.removeFromLeft (120));
        f.removeFromTop (6);
        customInfo.setBounds (f.removeFromTop (40));
    }
    // AI
    {
        auto a = left;
        auto top = a.removeFromTop (34);
        newChatBtn.setBounds (top.removeFromRight (90));
        top.removeFromRight (6);
        keyBtn.setBounds (top.removeFromRight (140));
        top.removeFromRight (10);
        aiInfo.setBounds (top.withHeight (40));
        a.removeFromTop (10);
        auto q = a.removeFromTop (28);
        const int qw = (q.getWidth() - 18) / 4;
        for (auto& b : quickBtns) { b.setBounds (q.removeFromLeft (qw)); q.removeFromLeft (6); }
        a.removeFromTop (24);
        auto in = a.removeFromBottom (32);
        sendBtn.setBounds (in.removeFromRight (80));
        in.removeFromRight (6);
        input.setBounds (in);
        a.removeFromBottom (8);
        chatLog.setBounds (a);
    }
}

//==============================================================================
void StyleCoachEditor::timerCallback()
{
    const auto mix = proc.mixSnapshot();
    const auto target = proc.currentTarget();
    sc::Snapshot ref; juce::String refName;
    const bool hasRef = proc.referenceSnapshot (ref, refName) && proc.param (sc::pCompareTo) == 0;
    const bool mastering = proc.param (sc::pStage) == 1;

    if (page == TonePage) spectrum.setData (mix, target, hasRef ? &ref : nullptr, refName);
    if (page == LevelsPage)
    {
        loudness.setData (mix, proc.loudnessHistory(), sc::goalLufs (proc.param (sc::pGoal), proc.selectedStyleTarget().lufs), mastering, target);
        width.setData (mix, target, hasRef ? &ref : nullptr);
    }
    if (page == RefsPage) refreshReferencePage();
    refreshEnergy();

    const auto in = proc.advisorInput();
    scores.setScores (sc::score (in), mix.valid);

    const int mon = proc.param (sc::pMonitor);
    mixBtn.setToggleState (mon == 0, juce::dontSendNotification);
    refBtn.setToggleState (mon == 1, juce::dontSendNotification);
    const int slot = proc.param (sc::pRefSlot);
    auto t = proc.references.get (slot);
    juce::String refLabel = "Reference " + juce::String::charToString ((juce::juce_wchar) ('A' + slot));
    if (t == nullptr) refLabel << " (empty)";
    else if (proc.param (sc::pLevelMatch) != 0) refLabel << "  " << (proc.getRefGainDb() >= 0 ? "+" : "") << juce::String (proc.getRefGainDb(), 1) << " dB";
    refBtn.setButtonText (refLabel);

    const double now = juce::Time::getMillisecondCounterHiRes();
    if (! showTop3 && now - lastTipsTime > 2000) refreshTips (false);
}

void StyleCoachEditor::refreshEnergy()
{
    const auto* t = proc.activeTemplate();
    const int tpl = t != nullptr ? (int) (t - sc::genreTemplates().data()) : -1;
    const int ver = proc.energyVersion();
    if (ver == lastEnergyVer && tpl == lastTemplate) return;
    lastEnergyVer = ver; lastTemplate = tpl;

    const auto alerts = proc.alerts();
    alertsTab.setButtonText (alerts.activeCount() > 0 ? "Alerts (" + juce::String (alerts.activeCount()) + ")" : juce::String ("Alerts"));
    alertsTab.setColour (juce::TextButton::textColourOffId, alerts.activeCount() > 0 ? bad : text);
    if (page == AlertsPage) alertsView.setData (alerts, 0, proc.arrangementReport().seconds > 0);
    if (page == EnergyPage)
    {
        const auto rep = proc.arrangementReport();
        energy.setData (rep, t);
        juce::String s;
        if (rep.valid && ! rep.sections.empty())
        {
            s << "Sections:  ";
            for (auto& sec : rep.sections)
                s << juce::String (juce::roundToInt (sec.start) / 60) << ":" << juce::String (juce::roundToInt (sec.start) % 60).paddedLeft ('0', 2)
                  << " " << juce::String (sec.label).toLowerCase() << " (" << juce::roundToInt (sec.energy) << ")   ";
            s << "\n\n";
        }
        int shown = 0;
        for (auto& tip : rep.tips)
        {
            if (shown++ >= 3) break;
            s << juce::String (sc::severityName (tip.severity)).toUpperCase() << ": " << juce::String (tip.title) << "\n    " << juce::String (tip.how) << "\n";
        }
        energyNotes.setText (s, juce::dontSendNotification);
    }
}

void StyleCoachEditor::refreshTips (bool force)
{
    lastTipsTime = juce::Time::getMillisecondCounterHiRes();
    const auto in = proc.advisorInput();
    const auto tips = showTop3 ? sc::topTips (in, 3) : sc::advise (in);
    juce::String key;
    for (auto& t : tips) key << t.title << "|";
    if (! force && key == lastTipsKey) return;
    lastTipsKey = key;
    tipsList.setTips (tips, tipsView.getWidth() - tipsView.getScrollBarThickness());
    wrongBtn.setToggleState (showTop3, juce::dontSendNotification);
    allBtn.setToggleState (! showTop3, juce::dontSendNotification);
}

void StyleCoachEditor::refreshReferencePage()
{
    const int slot = proc.param (sc::pRefSlot);
    for (int i = 0; i < 4; ++i)
    {
        slotBtns[i].setToggleState (i == slot, juce::dontSendNotification);
        auto t = proc.references.get (i);
        slotBtns[i].setTooltip (t != nullptr ? t->name : juce::String ("Empty slot"));
        slotBtns[i].setColour (juce::TextButton::textColourOffId, t != nullptr ? refCol : dim);
    }
    auto t = proc.references.get (slot);
    waveform.setPlayhead (proc.getRefPositionSeconds(), proc.isMonitoringReference());

    const int v = proc.references.getVersion();
    if (v == lastRefVersion) return;
    lastRefVersion = v;

    waveform.setTrack (t);
    waveform.setRegion (proc.references.getRegion (slot));
    auto status = proc.references.getStatus (slot);
    refStatus.setText (status.isNotEmpty() ? status : (t != nullptr ? t->name : juce::String ("Slot is empty")), juce::dontSendNotification);
    refStatus.setColour (juce::Label::textColourId, status.isNotEmpty() ? warn : text);

    if (t != nullptr)
    {
        sc::Snapshot rs;
        const bool region = proc.references.getRegionSnapshot (slot, rs);
        const auto& s = region ? rs : t->full;
        auto f = [] (double x, int d = 1) { return x <= -69 ? juce::String ("--") : juce::String (x, d); };
        juce::String info;
        info << (region ? "Loop region" : "Whole track") << " (" << juce::String (juce::roundToInt (s.seconds)) << " s)\n"
             << "Integrated " << f (s.integrated) << " LUFS    True peak " << f (s.truePeak) << " dBTP    PLR " << f (s.plr) << " dB    LRA " << f (s.lra) << " LU\n"
             << "Width " << juce::String (juce::roundToInt (s.widthAll)) << "% (lows " << juce::String (juce::roundToInt (s.width[0])) << "%)    Correlation " << juce::String (s.correlation, 2) << "\n"
             << "Broad bands vs your target:  ";
        const auto target = proc.selectedStyleTarget();
        for (int gi = 0; gi < sc::kNumBroad; ++gi)
        {
            const double d = s.broad[(size_t) gi] - target.broad[(size_t) gi];
            info << sc::broadName (gi) << " " << (d >= 0 ? "+" : "") << juce::String (d, 1) << "   ";
        }
        info << "\nTip: set Compare To to Reference to see the difference curve against this track.";
        refInfo.setText (info, juce::dontSendNotification);
    }
    else refInfo.setText ({}, juce::dontSendNotification);

    if (proc.hasCustomTarget())
    {
        const auto c = proc.getCustomTarget();
        customInfo.setText ("Custom target: \"" + juce::String (c.name) + "\", " + juce::String (c.description)
                            + " Typical loudness " + juce::String (c.lufs, 1) + " LUFS. Select \"Custom\" in Target to use it.", juce::dontSendNotification);
    }
    else customInfo.setText ("No custom target yet. Load one or more references (A to D) of the sound you want, then build a target from them.", juce::dontSendNotification);
}

//==============================================================================
void StyleCoachEditor::loadReference()
{
    const int slot = proc.param (sc::pRefSlot);
    chooser = std::make_unique<juce::FileChooser> ("Load reference track", juce::File::getSpecialLocation (juce::File::userMusicDirectory),
                                                   sc::ReferenceLibrary::wildcard());
    juce::Component::SafePointer<StyleCoachEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe, slot] (const juce::FileChooser& fc)
    {
        if (safe == nullptr) return;
        const auto f = fc.getResult();
        if (f.existsAsFile()) { safe->proc.references.load (slot, f); safe->lastRefVersion = -1; }
    });
}

void StyleCoachEditor::buildCustomTarget()
{
    std::vector<sc::Snapshot> snaps;
    juce::StringArray names;
    for (int s = 0; s < sc::ReferenceLibrary::kSlots; ++s)
    {
        auto t = proc.references.get (s);
        if (t == nullptr) continue;
        sc::Snapshot rs;
        snaps.push_back (proc.references.getRegionSnapshot (s, rs) ? rs : t->full);
        names.add (t->name);
    }
    if (snaps.empty())
    {
        customInfo.setText ("Load at least one reference first.", juce::dontSendNotification);
        return;
    }
    const auto name = names.size() == 1 ? names[0] : names[0] + " + " + juce::String (names.size() - 1) + " more";
    auto t = sc::buildCustomTarget (snaps, name.toStdString());
    t.description = "Built from: " + names.joinIntoString (", ").toStdString() + ".";
    proc.setCustomTarget (t);
    proc.setParam (sc::pTarget, (float) sc::builtInTargets().size());
    lastRefVersion = -1;
    refreshTips (true);
}

void StyleCoachEditor::saveTarget()
{
    if (! proc.hasCustomTarget()) { customInfo.setText ("Build a custom target first.", juce::dontSendNotification); return; }
    const auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Style Coach").getChildFile ("Targets");
    dir.createDirectory();
    chooser = std::make_unique<juce::FileChooser> ("Save target", dir.getChildFile (juce::File::createLegalFileName (proc.getCustomTarget().name) + ".sctarget"), "*.sctarget");
    juce::Component::SafePointer<StyleCoachEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr || fc.getResult() == juce::File()) return;
        auto f = fc.getResult().withFileExtension ("sctarget");
        f.replaceWithText (safe->proc.getCustomTarget().serialise());
    });
}

void StyleCoachEditor::loadTarget()
{
    const auto dir = juce::File::getSpecialLocation (juce::File::userDocumentsDirectory).getChildFile ("Style Coach").getChildFile ("Targets");
    chooser = std::make_unique<juce::FileChooser> ("Load target", dir, "*.sctarget");
    juce::Component::SafePointer<StyleCoachEditor> safe (this);
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [safe] (const juce::FileChooser& fc)
    {
        if (safe == nullptr || ! fc.getResult().existsAsFile()) return;
        sc::Target t;
        if (sc::Target::deserialise (fc.getResult().loadFileAsString().toStdString(), t))
        {
            safe->proc.setCustomTarget (t);
            safe->proc.setParam (sc::pTarget, (float) sc::builtInTargets().size());
            safe->lastRefVersion = -1;
            safe->refreshTips (true);
        }
        else safe->customInfo.setText ("That file isn't a Style Coach target.", juce::dontSendNotification);
    });
}

//==============================================================================
void StyleCoachEditor::keyDialog()
{
    const auto s = proc.ai.getSettings();
    auto* w = new juce::AlertWindow ("AI coach settings",
                                     "Paste your Anthropic API key (from the Claude Console, console.anthropic.com). It's saved in your user settings "
                                     "folder on this computer, never in Live sets or presets. Leave it empty to use the ANTHROPIC_API_KEY environment variable.",
                                     juce::MessageBoxIconType::NoIcon);
    w->addTextEditor ("key", s.apiKey, "API key", true);
    w->addComboBox ("model", sc::AiCoach::modelNames(), "Model");
    if (auto* cb = w->getComboBoxComponent ("model")) cb->setSelectedItemIndex (std::max (0, sc::AiCoach::models().indexOf (s.model)));
    w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<StyleCoachEditor> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w] (int r)
    {
        if (r != 1 || safe == nullptr) return;
        sc::AiCoach::Settings ns;
        ns.apiKey = w->getTextEditorContents ("key");
        const int mi = w->getComboBoxComponent ("model") != nullptr ? w->getComboBoxComponent ("model")->getSelectedItemIndex() : 0;
        ns.model = sc::AiCoach::models()[juce::jlimit (0, sc::AiCoach::models().size() - 1, mi)];
        safe->proc.ai.setSettings (ns);
    }), true);
}

void StyleCoachEditor::appendChat (const juce::String& who, const juce::String& msg, juce::Colour c)
{
    chatLog.moveCaretToEnd();
    chatLog.setColour (juce::TextEditor::textColourId, c);
    chatLog.setFont (font (12.f, true));
    chatLog.insertTextAtCaret ((chatLog.isEmpty() ? juce::String() : juce::String ("\n\n")) + who + "\n");
    chatLog.setColour (juce::TextEditor::textColourId, text);
    chatLog.setFont (font (13.f));
    chatLog.insertTextAtCaret (msg);
    chatLog.moveCaretToEnd();
}

void StyleCoachEditor::sendQuestion (const juce::String& q)
{
    const auto question = q.trim();
    if (question.isEmpty()) return;
    if (proc.ai.isBusy()) { appendChat ("Style Coach", "Still thinking about the last question...", dim); return; }
    if (! proc.ai.hasKey()) { appendChat ("Style Coach", "Add your API key first (API key & model button).", warn); keyDialog(); return; }
    input.clear();
    appendChat ("You", question, mixCol);
    appendChat ("Claude", "Thinking...", dim);
    sendBtn.setEnabled (false);
    juce::Component::SafePointer<StyleCoachEditor> safe (this);
    proc.ai.ask (question, proc.analysisJson(), [safe] (bool ok, juce::String reply)
    {
        if (safe == nullptr) return;
        // replace the "Thinking..." line
        auto all = safe->chatLog.getText();
        const auto idx = all.lastIndexOf ("Thinking...");
        if (idx >= 0)
        {
            safe->chatLog.setHighlightedRegion ({ idx, idx + 11 });
            safe->chatLog.setColour (juce::TextEditor::textColourId, ok ? text : warn);
            safe->chatLog.setFont (font (13.f));
            safe->chatLog.insertTextAtCaret (reply);
        }
        else safe->appendChat ("Claude", reply, ok ? text : warn);
        safe->chatLog.setColour (juce::TextEditor::textColourId, text);
        safe->chatLog.moveCaretToEnd();
        safe->sendBtn.setEnabled (true);
    });
}
