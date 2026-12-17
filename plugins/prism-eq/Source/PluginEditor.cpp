#include "PluginEditor.h"
#include "Presets.h"

using namespace ui;

PrismEqEditor::PrismEqEditor (PrismEqProcessor& p)
    : AudioProcessorEditor (&p), proc (p), graph (p), bandPanel (p), smartPanel (p), matchPanel (p), spacerPanel (p), instancePanel (p, graph), colourPanel (p), splitPanel (p), pitchPanel (p), maskPanel (p)
{
    setLookAndFeel (&laf);
    for (auto* c : std::initializer_list<juce::Component*> { &graph, &bandPanel, &smartPanel, &matchPanel, &spacerPanel, &instancePanel, &colourPanel, &splitPanel, &pitchPanel, &maskPanel,
            &presetBtn, &prevBtn, &nextBtn, &saveBtn, &abA, &abB, &abCopy, &undoBtn, &redoBtn, &anaBtn, &phase, &outSlider, &scaleSlider, &outLbl, &scaleLbl, &titleLbl,
            &autoGain, &bypass })
        addAndMakeVisible (c);
    for (auto& t : tabs) addAndMakeVisible (t);

    phase.attach (proc.apvts, "phase");
    autoGain.attach (proc.apvts, "autogain"); bypass.attach (proc.apvts, "bypass");
    for (auto* s : { &outSlider, &scaleSlider })
    {
        s->setSliderStyle (juce::Slider::LinearHorizontal);
        s->setTextBoxStyle (juce::Slider::TextBoxRight, false, 58, 20);
        s->setColour (juce::Slider::thumbColourId, col::accent); s->setColour (juce::Slider::trackColourId, col::accent.withAlpha (0.5f));
    }
    outAtt = std::make_unique<juce::SliderParameterAttachment> (*proc.apvts.getParameter ("out"), outSlider, &proc.undo);
    scaleAtt = std::make_unique<juce::SliderParameterAttachment> (*proc.apvts.getParameter ("scale"), scaleSlider, &proc.undo);
    outSlider.setDoubleClickReturnValue (true, 0.0); scaleSlider.setDoubleClickReturnValue (true, 100.0);
    for (auto* l : { &outLbl, &scaleLbl }) { l->setFont (juce::Font (juce::FontOptions (11.5f))); l->setColour (juce::Label::textColourId, col::dim); }
    titleLbl.setFont (juce::Font (juce::FontOptions (juce::Font::getDefaultSansSerifFontName(), 16.f, juce::Font::bold)));
    titleLbl.setColour (juce::Label::textColourId, col::accent);

    presetBtn.onClick = [this] { showPresetMenu(); };
    prevBtn.onClick = [this] { stepPreset (-1); };
    nextBtn.onClick = [this] { stepPreset (1); };
    saveBtn.onClick = [this]
    {
        auto* w = new juce::AlertWindow ("Save preset", "Name for the preset:", juce::MessageBoxIconType::NoIcon);
        w->addTextEditor ("name", currentFactory >= 0 ? juce::String ("My ") + currentPreset : currentPreset);
        w->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
        w->enterModalState (true, juce::ModalCallbackFunction::create ([this, w] (int r)
        {
            if (r == 1) { const auto n = w->getTextEditorContents ("name").trim(); if (n.isNotEmpty() && presets::saveUser (proc, n)) { currentPreset = n; currentFactory = -1; presetBtn.setButtonText (n); rememberPreset(); } }
        }), true);
    };
    abA.setClickingTogglesState (false); abB.setClickingTogglesState (false);
    auto refreshPresetName = [this]
    {
        currentPreset = proc.apvts.state.getProperty ("presetName", "Init").toString();
        currentFactory = juce::jlimit (-1, (int) presets::factory().size() - 1, (int) proc.apvts.state.getProperty ("presetFactory", -1));
        presetBtn.setButtonText (currentPreset);
    };
    abA.onClick = [this, refreshPresetName] { if (proc.abSlot != 0) { proc.switchAB(); refreshPresetName(); } };
    abB.onClick = [this, refreshPresetName] { if (proc.abSlot != 1) { proc.switchAB(); refreshPresetName(); } };
    abCopy.onClick = [this] { proc.copyAB (proc.abSlot, 1 - proc.abSlot); abCopy.setButtonText (proc.abSlot == 0 ? "A>B" : "B>A"); };
    undoBtn.onClick = [this] { proc.undo.undo(); };
    redoBtn.onClick = [this] { proc.undo.redo(); };
    anaBtn.onClick = [this] { showAnalyzerMenu(); };
    for (int i = 0; i < kTabs; ++i) { tabs[i].setClickingTogglesState (false); tabs[i].onClick = [this, i] { selectTab (i); }; }

    currentPreset = proc.apvts.state.getProperty ("presetName", "Init").toString();
    currentFactory = juce::jlimit (-1, (int) presets::factory().size() - 1, (int) proc.apvts.state.getProperty ("presetFactory", -1));
    presetBtn.setButtonText (currentPreset);

    graph.onSelect = [this] (int i) { bandPanel.setBand (i); if (i >= 0) selectTab (0); };
    bandPanel.setBand (-1);
    selectTab (0);

    constrainer.setMinimumSize (1100, 640); constrainer.setMaximumSize (1900, 1200);
    setConstrainer (&constrainer);
    setResizable (true, true);
    setSize (1240, 740);
    startTimerHz (15);
}

PrismEqEditor::~PrismEqEditor() { setLookAndFeel (nullptr); }

void PrismEqEditor::selectTab (int t)
{
    tab = t;
    bandPanel.setVisible (t == 0); smartPanel.setVisible (t == 1); matchPanel.setVisible (t == 2); spacerPanel.setVisible (t == 3); instancePanel.setVisible (t == 4);
    colourPanel.setVisible (t == 5); splitPanel.setVisible (t == 6); pitchPanel.setVisible (t == 7); maskPanel.setVisible (t == 8);
    graph.showSmartCurve = (t == 1); graph.showMatchCurve = (t == 2);
    for (int i = 0; i < kTabs; ++i) tabs[i].setToggleState (i == t, juce::dontSendNotification);
}

void PrismEqEditor::timerCallback()
{
    undoBtn.setEnabled (proc.undo.canUndo()); redoBtn.setEnabled (proc.undo.canRedo());
    abA.setToggleState (proc.abSlot == 0, juce::dontSendNotification); abB.setToggleState (proc.abSlot == 1, juce::dontSendNotification);
    abCopy.setButtonText (proc.abSlot == 0 ? "A>B" : "B>A");
    meterIn = juce::jmax (proc.inPeak.load(), meterIn * 0.85f); meterOut = juce::jmax (proc.outPeak.load(), meterOut * 0.85f);
    repaint (meterArea);
}

void PrismEqEditor::paint (juce::Graphics& g)
{
    g.fillAll (col::bg);
    g.setColour (col::panel); g.fillRect (0, 0, getWidth(), 46);
    g.setColour (col::line); g.drawHorizontalLine (46, 0, (float) getWidth());
    auto bar = [&] (juce::Rectangle<int> r, float peak)
    {
        g.setColour (col::bg); g.fillRoundedRectangle (r.toFloat(), 2.f);
        const float db = juce::Decibels::gainToDecibels (peak, -60.f);
        const float v = juce::jlimit (0.f, 1.f, (db + 60.f) / 60.f);
        g.setColour (db > -0.5f ? col::warn : col::accent);
        g.fillRoundedRectangle (r.toFloat().withTrimmedRight (r.getWidth() * (1.f - v)), 2.f);
    };
    auto m = meterArea;
    bar (m.removeFromTop (8), meterIn); m.removeFromTop (3); bar (m.removeFromTop (8), meterOut);
}

void PrismEqEditor::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop (46).reduced (8, 8);
    titleLbl.setBounds (top.removeFromLeft (84));
    prevBtn.setBounds (top.removeFromLeft (22)); top.removeFromLeft (2);
    presetBtn.setBounds (top.removeFromLeft (150)); top.removeFromLeft (2);
    nextBtn.setBounds (top.removeFromLeft (22)); top.removeFromLeft (4);
    saveBtn.setBounds (top.removeFromLeft (44)); top.removeFromLeft (8);
    abA.setBounds (top.removeFromLeft (24)); abB.setBounds (top.removeFromLeft (24)); top.removeFromLeft (2); abCopy.setBounds (top.removeFromLeft (38)); top.removeFromLeft (8);
    undoBtn.setBounds (top.removeFromLeft (42)); top.removeFromLeft (2); redoBtn.setBounds (top.removeFromLeft (42)); top.removeFromLeft (8);
    phase.setBounds (top.removeFromLeft (132)); top.removeFromLeft (6);
    anaBtn.setBounds (top.removeFromLeft (66)); top.removeFromLeft (8);
    meterArea = top.removeFromRight (54).withTrimmedTop (4).withTrimmedBottom (4);
    top.removeFromRight (6);
    bypass.setBounds (top.removeFromRight (58)); top.removeFromRight (4);
    autoGain.setBounds (top.removeFromRight (70)); top.removeFromRight (8);
    const int sw = juce::jmax (70, juce::jmin (130, top.getWidth() / 2 - 56));
    outSlider.setBounds (top.removeFromRight (sw)); outLbl.setBounds (top.removeFromRight (44)); top.removeFromRight (4);
    scaleSlider.setBounds (top.removeFromRight (sw)); scaleLbl.setBounds (top.removeFromRight (58));

    auto bottom = r.removeFromBottom (186);
    auto tabRow = bottom.removeFromTop (26).reduced (6, 2);
    for (auto& t : tabs) { t.setBounds (tabRow.removeFromLeft (92)); tabRow.removeFromLeft (3); }
    bottom.reduce (6, 2);
    for (auto* c : std::initializer_list<juce::Component*> { &bandPanel, &smartPanel, &matchPanel, &spacerPanel, &instancePanel, &colourPanel, &splitPanel, &pitchPanel, &maskPanel }) c->setBounds (bottom);
    graph.setBounds (r.reduced (6, 6));
    // meters: two slim bars (in on top, out below)
}

void PrismEqEditor::stepPreset (int dir)
{
    const int n = (int) presets::factory().size();
    if (n == 0) return;
    int idx = currentFactory < 0 ? (dir > 0 ? 0 : n - 1) : (currentFactory + dir + n) % n;
    presets::applyFactory (proc, idx);
    currentFactory = idx; currentPreset = presets::factory()[(size_t) idx].name; presetBtn.setButtonText (currentPreset);
    rememberPreset();
}

void PrismEqEditor::rememberPreset()
{
    // stored in the state tree so the name comes back with the Live set (and after reopening the editor)
    proc.apvts.state.setProperty ("presetName", currentPreset, nullptr);
    proc.apvts.state.setProperty ("presetFactory", currentFactory, nullptr);
}

void PrismEqEditor::showPresetMenu()
{
    juce::PopupMenu m;
    const auto& f = presets::factory();
    juce::StringArray cats;
    for (auto& p : f) cats.addIfNotAlreadyThere (p.category);
    for (auto& c : cats)
    {
        juce::PopupMenu sub;
        for (int i = 0; i < (int) f.size(); ++i) if (f[(size_t) i].category == c) sub.addItem (1000 + i, f[(size_t) i].name, true, i == currentFactory);
        m.addSubMenu (c, sub);
    }
    auto users = presets::userPresets();
    if (! users.isEmpty())
    {
        juce::PopupMenu sub;
        for (int i = 0; i < users.size(); ++i) sub.addItem (5000 + i, users[i].getFileNameWithoutExtension());
        m.addSeparator(); m.addSubMenu ("User", sub);
    }
    m.addSeparator(); m.addItem (9000, "Open preset folder");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&presetBtn), [this, users] (int r)
    {
        if (r >= 1000 && r < 5000)
        {
            presets::applyFactory (proc, r - 1000); currentFactory = r - 1000;
            currentPreset = presets::factory()[(size_t) currentFactory].name; presetBtn.setButtonText (currentPreset);
            rememberPreset();
        }
        else if (r >= 5000 && r < 9000 && r - 5000 < users.size())
        {
            if (presets::loadUser (proc, users[r - 5000])) { currentFactory = -1; currentPreset = users[r - 5000].getFileNameWithoutExtension(); presetBtn.setButtonText (currentPreset); rememberPreset(); }
        }
        else if (r == 9000) presets::userDir().revealToUser();
    });
}

void PrismEqEditor::showAnalyzerMenu()
{
    juce::PopupMenu m;
    const char* modes[] = { "Off", "Pre", "Post", "Pre + Post", "Sidechain" };
    juce::PopupMenu mm; for (int i = 0; i < 5; ++i) mm.addItem (100 + i, modes[i], true, proc.anaMode == i);
    m.addSubMenu ("Display", mm);
    const char* res[] = { "Low", "Medium", "High", "Maximum" };
    juce::PopupMenu rm; for (int i = 0; i < 4; ++i) rm.addItem (200 + i, res[i], true, proc.anaRes.load() == i);
    m.addSubMenu ("Resolution", rm);
    const char* sp[] = { "Very slow", "Slow", "Medium", "Fast" };
    juce::PopupMenu sm; for (int i = 0; i < 4; ++i) sm.addItem (300 + i, sp[i], true, proc.anaSpeed.load() == i);
    m.addSubMenu ("Speed", sm);
    const char* tl[] = { "0 dB/oct", "3 dB/oct", "4.5 dB/oct", "6 dB/oct" };
    juce::PopupMenu tm; for (int i = 0; i < 4; ++i) tm.addItem (400 + i, tl[i], true, proc.anaTilt == i);
    m.addSubMenu ("Tilt", tm);
    const char* rg[] = { "60 dB", "90 dB", "120 dB" };
    juce::PopupMenu gm; for (int i = 0; i < 3; ++i) gm.addItem (500 + i, rg[i], true, proc.anaRange == i);
    m.addSubMenu ("Analyzer range", gm);
    const char* dr[] = { "+/- 3 dB", "+/- 6 dB", "+/- 12 dB", "+/- 30 dB" };
    juce::PopupMenu dm; for (int i = 0; i < 4; ++i) dm.addItem (600 + i, dr[i], true, proc.dbRange == i);
    m.addSubMenu ("EQ range", dm);
    m.addSeparator();
    m.addItem (700, "Freeze analyzer", true, proc.freeze);
    m.addItem (701, "Piano keyboard", true, proc.pianoOn);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anaBtn), [this] (int r)
    {
        if (r >= 100 && r < 105) proc.anaMode = r - 100;
        else if (r >= 200 && r < 204) proc.anaRes = r - 200;
        else if (r >= 300 && r < 304) proc.anaSpeed = r - 300;
        else if (r >= 400 && r < 404) proc.anaTilt = r - 400;
        else if (r >= 500 && r < 503) proc.anaRange = r - 500;
        else if (r >= 600 && r < 604) proc.dbRange = r - 600;
        else if (r == 700) proc.freeze = ! proc.freeze;
        else if (r == 701) { proc.pianoOn = ! proc.pianoOn; resized(); }
    });
}
