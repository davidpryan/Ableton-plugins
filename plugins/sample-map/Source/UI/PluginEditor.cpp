#include "PluginEditor.h"

namespace sm
{
using namespace ui;

void DragOutButton::mouseDrag(const juce::MouseEvent& e)
{
    if (started || e.getDistanceFromDragStart() < 6 || ! makeFile) return;
    started = true;
    auto f = makeFile();
    if (f.existsAsFile()) juce::DragAndDropContainer::performExternalDragDropOfFiles({ f.getFullPathName() }, false, this);
}

namespace
{
const char* kKnobIds[6] = { "level", "pan", "tune", "decay", "filter", "start" };
const char* kKnobNames[6] = { "Level", "Pan", "Tune", "Decay", "Filter", "Start" };
const int kLengths[] = { 8, 12, 16, 24, 32 };
}

SampleMapEditor::SampleMapEditor(SampleMapProcessor& p)
    : juce::AudioProcessorEditor(p), proc(p), map(p), grid(p)
{
    setLookAndFeel(&lnf);

    // Top bar
    for (int i = 0; i < proc.getNumPrograms(); ++i) kitBox.addItem(proc.getProgramName(i), i + 1);
    kitBox.setTextWhenNothingSelected("Kits");
    kitBox.setTooltip("Factory kits: generated sounds plus a pattern. They work without any sample library.");
    kitBox.onChange = [this] {
        const int id = kitBox.getSelectedId();
        if (id > 0) { proc.applyKit(id - 1); refreshPads(); setInfo("Loaded kit: " + proc.kitName); }
    };
    addAndMakeVisible(kitBox);
    addFolderBtn.setTooltip("Pick a folder of samples. Sample Map analyses every sound in it (and its subfolders) and draws the map.");
    addFolderBtn.onClick = [this] { chooseFolder(); };
    foldersBtn.setTooltip("Library folders: rescan or remove them");
    foldersBtn.onClick = [this] { showFolderMenu(); };
    addAndMakeVisible(addFolderBtn);
    addAndMakeVisible(foldersBtn);
    statusLabel.setColour(juce::Label::textColourId, colours::dim);
    statusLabel.setFont(juce::FontOptions(12.0f));
    addAndMakeVisible(statusLabel);
    hoverToggle.setToggleState(proc.hoverPreview.load(), juce::dontSendNotification);
    hoverToggle.setTooltip("Play sounds as the mouse moves over them on the map");
    hoverToggle.onClick = [this] { proc.hoverPreview.store(hoverToggle.getToggleState()); };
    addAndMakeVisible(hoverToggle);
    master.setTooltip("Master level");
    masterAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, "master", master);
    addAndMakeVisible(master);

    // Map + filters
    map.onAssign = [this] (int idx) {
        auto snap = proc.library->snapshot();
        if (! snap || idx < 0 || idx >= (int) snap->entries.size()) return;
        if (proc.setPadFile(selectedPad, juce::File(snap->entries[(size_t) idx].path))) proc.triggerPad(selectedPad);
        setInfo("Pad " + juce::String(selectedPad + 1) + ": " + snap->entries[(size_t) idx].name);
        refreshPads();
    };
    map.onInfo = [this] (const juce::String& s) { setInfo(s); };
    addAndMakeVisible(map);
    search.setTextToShowWhenEmpty("Search names...", colours::dim);
    search.onTextChange = [this] { updateFilter(); };
    addAndMakeVisible(search);
    for (int c = 0; c < kNumCategories; ++c)
    {
        auto b = std::make_unique<juce::TextButton>(categoryName((Category) c));
        b->setClickingTogglesState(true);
        b->setToggleState(true, juce::dontSendNotification);
        b->setColour(juce::TextButton::buttonOnColourId, colours::category((Category) c));
        b->setTooltip("Show or hide " + juce::String(categoryName((Category) c)) + " sounds. Right-click to show only this kind.");
        b->onClick = [this] { updateFilter(); };
        b->onStateChange = [] {};
        addAndMakeVisible(*b);
        catButtons[(size_t) c] = std::move(b);
    }

    // Selected pad
    padTitle.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    addAndMakeVisible(padTitle);
    for (int k = 0; k < 6; ++k)
    {
        knobs[(size_t) k].setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        knobs[(size_t) k].setTextBoxStyle(juce::Slider::TextBoxBelow, false, 56, 14);
        addAndMakeVisible(knobs[(size_t) k]);
        knobLabels[(size_t) k].setText(kKnobNames[k], juce::dontSendNotification);
        knobLabels[(size_t) k].setJustificationType(juce::Justification::centred);
        knobLabels[(size_t) k].setFont(juce::FontOptions(11.0f));
        knobLabels[(size_t) k].setColour(juce::Label::textColourId, colours::dim);
        addAndMakeVisible(knobLabels[(size_t) k]);
    }
    knobs[3].setTooltip("Decay: shortens the sound. All the way right plays the whole sample.");
    knobs[4].setTooltip("Filter: left of centre is low-pass (darker), right is high-pass (thinner)");
    knobs[5].setTooltip("Start: skip the beginning of the sample");
    chokeBox.addItem("No choke", 1);
    for (int i = 1; i <= 4; ++i) chokeBox.addItem("Choke " + juce::String(i), i + 1);
    chokeBox.setTooltip("Pads in the same choke group cut each other off (like an open hat closed by the closed hat)");
    chokeBox.onChange = [this] { proc.choke[(size_t) selectedPad].store(juce::jmax(0, chokeBox.getSelectedId() - 1)); };
    addAndMakeVisible(chokeBox);
    reverseToggle.onClick = [this] { proc.reverse[(size_t) selectedPad].store(reverseToggle.getToggleState()); proc.triggerPad(selectedPad); };
    addAndMakeVisible(reverseToggle);
    addAndMakeVisible(muteToggle);
    similarBtn.setTooltip("Ring the library sounds closest to this pad on the map");
    similarBtn.onClick = [this] { map.highlightSimilarTo(selectedPad); };
    addAndMakeVisible(similarBtn);

    // Generator
    genTitle.setText("Drum generator", juce::dontSendNotification);
    genTitle.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    addAndMakeVisible(genTitle);
    for (int c = 0; c < (int) Category::Other; ++c) genCat.addItem(categoryName((Category) c), c + 1);
    genCat.setTooltip("What kind of hit to generate");
    addAndMakeVisible(genCat);
    genVar.setRange(0.0, 1.0, 0.01);
    genVar.setValue(0.6, juce::dontSendNotification);
    genVar.setTooltip("Variation: low keeps hits close to a classic sound of this kind, high gets more unusual");
    addAndMakeVisible(genVar);
    genVarLabel.setText("Variation", juce::dontSendNotification);
    genVarLabel.setFont(juce::FontOptions(11.0f));
    genVarLabel.setColour(juce::Label::textColourId, colours::dim);
    addAndMakeVisible(genVarLabel);
    genNewBtn.setTooltip("Make a brand-new hit of this kind on the selected pad");
    genNewBtn.onClick = [this] {
        const auto c = (Category) juce::jmax(0, genCat.getSelectedId() - 1);
        proc.generateForPad(selectedPad, c, (float) genVar.getValue(), false, (uint32_t) rng.nextInt(1000000) + 1);
        proc.triggerPad(selectedPad);
        refreshPads();
    };
    genVaryBtn.setTooltip("Make a variation of the selected pad's current sound (works on samples too)");
    genVaryBtn.onClick = [this] {
        const auto c = (Category) juce::jmax(0, genCat.getSelectedId() - 1);
        proc.generateForPad(selectedPad, c, juce::jmax(0.1f, (float) genVar.getValue() * 0.6f), true, (uint32_t) rng.nextInt(1000000) + 1);
        proc.triggerPad(selectedPad);
        refreshPads();
    };
    genSaveBtn.setTooltip("Save the selected generated hit as a WAV in Documents/Sample Map/Generated and add it to the map");
    genSaveBtn.onClick = [this] {
        auto f = proc.saveGeneratedToLibrary(selectedPad);
        setInfo(f.existsAsFile() ? "Saved " + f.getFullPathName() : juce::String("Only generated hits can be saved (this pad holds a file already)."));
    };
    for (auto* b : { &genNewBtn, &genVaryBtn, &genSaveBtn }) addAndMakeVisible(b);

    // Kit
    randomKitBtn.setTooltip("Fill unlocked pads with random library sounds of the right kind (kick on pad 1, snare on 2...)");
    randomKitBtn.onClick = [this] {
        auto snap = proc.library->snapshot();
        const bool hasLib = snap && ! snap->entries.empty();
        proc.randomKit((uint32_t) rng.nextInt(1000000), true);
        setInfo(hasLib ? "Random kit from your library. Lock pads you like and roll again." : "No library yet, so the kit is generated. Add a folder to use your samples.");
        refreshPads();
    };
    genKitBtn.setTooltip("Fill unlocked pads with newly generated hits");
    genKitBtn.onClick = [this] { proc.randomKit((uint32_t) rng.nextInt(1000000), false); refreshPads(); setInfo("Generated a new kit."); };
    exportBtn.setTooltip("Save all eight pads as WAVs (with their settings) and the pattern as MIDI into a folder");
    exportBtn.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser>("Export kit to folder", juce::File::getSpecialLocation(juce::File::userDocumentsDirectory));
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc) {
            auto dir = fc.getResult();
            if (dir == juce::File()) return;
            auto out = proc.exportKit(dir.getChildFile(juce::File::createLegalFileName(proc.kitName)));
            setInfo("Exported kit to " + out.getFullPathName());
        });
    };
    for (auto* b : { &randomKitBtn, &genKitBtn, &exportBtn }) addAndMakeVisible(b);

    // Pads
    for (int i = 0; i < kNumPads; ++i)
    {
        pads[(size_t) i] = std::make_unique<PadView>(proc, i);
        pads[(size_t) i]->onSelect = [this] (int pp) { selectPad(pp); };
        pads[(size_t) i]->onMessage = [this] (int, const juce::String& s) { setInfo(s); };
        addAndMakeVisible(*pads[(size_t) i]);
    }

    // Sequencer
    grid.onLaneClicked = [this] (int l) { selectPad(l); };
    addAndMakeVisible(grid);
    playBtn.setClickingTogglesState(true);
    playBtn.setTooltip("Play the pattern on its own clock (for auditioning while Live is stopped)");
    playBtn.onClick = [this] { proc.internalPlay.store(playBtn.getToggleState()); };
    addAndMakeVisible(playBtn);
    followToggle.setTooltip("Play the pattern in time with Live whenever Live is playing");
    followAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, "follow", followToggle);
    addAndMakeVisible(followToggle);
    rateBox.addItemList({ "1/8", "1/16", "1/32", "1/16T" }, 1);
    rateAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(proc.apvts, "rate", rateBox);
    rateBox.setTooltip("Step length");
    addAndMakeVisible(rateBox);
    for (int i = 0; i < 5; ++i) lengthBox.addItem(juce::String(kLengths[i]) + " steps", kLengths[i]);
    lengthBox.setSelectedId(proc.pattern.length.load(), juce::dontSendNotification);
    lengthBox.onChange = [this] { proc.pattern.length.store(juce::jmax(1, lengthBox.getSelectedId())); grid.repaint(); };
    addAndMakeVisible(lengthBox);
    swingAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, "swing", swing);
    swing.setTooltip("Swing: delays every second step");
    addAndMakeVisible(swing);
    swingLabel.setText("Swing", juce::dontSendNotification);
    swingLabel.setFont(juce::FontOptions(11.0f));
    swingLabel.setColour(juce::Label::textColourId, colours::dim);
    addAndMakeVisible(swingLabel);
    for (int s = 0; s < (int) PatternStyle::Count; ++s) styleBox.addItem(patternStyleName((PatternStyle) s), s + 1);
    styleBox.setSelectedId(1, juce::dontSendNotification);
    styleBox.setTooltip("Pattern style for Generate");
    addAndMakeVisible(styleBox);
    genPatBtn.setTooltip("Write a new pattern in this style for the unlocked pads (it knows which pad is the kick, snare, hat...)");
    genPatBtn.onClick = [this] {
        proc.generatePatternFor((PatternStyle) juce::jmax(0, styleBox.getSelectedId() - 1), (uint32_t) rng.nextInt(1000000));
        lengthBox.setSelectedId(proc.pattern.length.load(), juce::dontSendNotification);
        grid.repaint();
    };
    clearBtn.onClick = [this] { proc.pattern.clear(); ++proc.stateVersion; grid.repaint(); };
    dragMidiBtn.setTooltip("Drag this onto a MIDI track in Live to drop the pattern as a 4x clip (pads are notes C1 to G1)");
    dragMidiBtn.makeFile = [this] {
        auto dir = juce::File::getSpecialLocation(juce::File::tempDirectory).getChildFile("Sample Map");
        dir.createDirectory();
        return proc.writePatternMidi(dir.getChildFile(juce::File::createLegalFileName(proc.kitName) + " pattern.mid"));
    };
    dragMidiBtn.onClick = [this] { setInfo("Drag the button onto a MIDI track to drop the pattern as a clip."); };
    for (auto* b : { &genPatBtn, &clearBtn }) addAndMakeVisible(b);
    addAndMakeVisible(dragMidiBtn);
    infoLabel.setColour(juce::Label::textColourId, colours::dim);
    infoLabel.setFont(juce::FontOptions(12.0f));
    addAndMakeVisible(infoLabel);
    setInfo("Tip: hover the map to listen, double-click to load a sound onto the selected pad.");

    setSize(1180, 800);
    selectPad(0);
    startTimerHz(30);
}

SampleMapEditor::~SampleMapEditor()
{
    stopTimer();
    for (auto& a : knobAtts) a.reset();
    muteAtt.reset();
    setLookAndFeel(nullptr);
}

void SampleMapEditor::selectPad(int p)
{
    selectedPad = juce::jlimit(0, kNumPads - 1, p);
    for (int i = 0; i < kNumPads; ++i) pads[(size_t) i]->setSelected(i == selectedPad);
    padTitle.setText("Pad " + juce::String(selectedPad + 1), juce::dontSendNotification);
    padTitle.setColour(juce::Label::textColourId, colours::pad(selectedPad));
    for (int k = 0; k < 6; ++k)
    {
        knobAtts[(size_t) k].reset();
        knobs[(size_t) k].setColour(juce::Slider::rotarySliderFillColourId, colours::pad(selectedPad));
        knobAtts[(size_t) k] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(
            proc.apvts, SampleMapProcessor::padParamId(selectedPad, kKnobIds[k]), knobs[(size_t) k]);
    }
    muteAtt.reset();
    muteAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, SampleMapProcessor::padParamId(selectedPad, "mute"), muteToggle);
    chokeBox.setSelectedId(proc.choke[(size_t) selectedPad].load() + 1, juce::dontSendNotification);
    reverseToggle.setToggleState(proc.reverse[(size_t) selectedPad].load(), juce::dontSendNotification);
    const auto src = proc.getPadSource(selectedPad);
    const auto cat = (src.type == PadSource::Type::Empty || src.category == Category::Other) ? padRole(selectedPad) : src.category;
    genCat.setSelectedId((int) cat + 1, juce::dontSendNotification);
    map.setSelectedPad(selectedPad);
}

void SampleMapEditor::refreshPads()
{
    for (auto& pv : pads) pv->refresh();
    grid.repaint();
    selectPad(selectedPad);
    lastStateVersion = proc.stateVersion.load();
}

void SampleMapEditor::updateFilter()
{
    uint32_t mask = 0;
    for (int c = 0; c < kNumCategories; ++c)
        if (catButtons[(size_t) c]->getToggleState()) mask |= 1u << c;
    map.setFilter(search.getText(), mask);
}

void SampleMapEditor::chooseFolder()
{
    chooser = std::make_unique<juce::FileChooser>("Choose a folder of samples", juce::File::getSpecialLocation(juce::File::userMusicDirectory));
    chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& fc) {
        auto dir = fc.getResult();
        if (dir.isDirectory()) { proc.library->addFolder(dir); setInfo("Scanning " + dir.getFullPathName() + "..."); }
    });
}

void SampleMapEditor::showFolderMenu()
{
    juce::PopupMenu m;
    const auto folders = proc.library->getFolders();
    m.addSectionHeader("Library folders");
    if (folders.isEmpty()) m.addItem(-1, "(none yet)", false);
    juce::PopupMenu remove;
    for (int i = 0; i < folders.size(); ++i)
    {
        m.addItem(-1, folders[i], false);
        remove.addItem(100 + i, folders[i]);
    }
    m.addSeparator();
    m.addItem(1, "Add folder...");
    m.addItem(2, "Rescan all");
    m.addSubMenu("Remove folder", remove, ! folders.isEmpty());
    m.addItem(3, "Open generated-hits folder");
    m.showMenuAsync(juce::PopupMenu::Options().withTargetComponent(&foldersBtn), [this, folders] (int r) {
        if (r == 1) chooseFolder();
        else if (r == 2) proc.library->rescan();
        else if (r == 3) { auto d = Library::generatedFolder(); d.createDirectory(); d.startAsProcess(); }
        else if (r >= 100 && r - 100 < folders.size()) proc.library->removeFolder(folders[r - 100]);
    });
}

void SampleMapEditor::timerCallback()
{
    for (int i = 0; i < kNumPads; ++i)
    {
        const float a = proc.takePadActivity(i);
        if (a > 0.02f) pads[(size_t) i]->setActivity(juce::jmin(1.0f, a * 1.5f));
        else pads[(size_t) i]->decay();
    }
    grid.setPlayStep(proc.getCurrentStep());
    playBtn.setToggleState(proc.internalPlay.load(), juce::dontSendNotification);
    auto st = proc.library->getStatus();
    if (proc.library->isBusy() && proc.library->getProgress() < 0.999f && proc.library->getProgress() > 0.0f)
        st << "  (" << juce::String(juce::roundToInt(proc.library->getProgress() * 100)) << "%)";
    if (statusLabel.getText() != st) statusLabel.setText(st, juce::dontSendNotification);
    if (proc.stateVersion.load() != lastStateVersion)
    {
        refreshPads();
        lengthBox.setSelectedId(proc.pattern.length.load(), juce::dontSendNotification);
        if (kitBox.getText() != proc.kitName) kitBox.setText(proc.kitName, juce::dontSendNotification);
        hoverToggle.setToggleState(proc.hoverPreview.load(), juce::dontSendNotification);
    }
}

void SampleMapEditor::paint(juce::Graphics& g)
{
    g.fillAll(colours::bg);
    auto top = getLocalBounds().removeFromTop(44);
    g.setColour(colours::panel);
    g.fillRect(top);
    g.setColour(colours::accent);
    g.setFont(juce::FontOptions(19.0f, juce::Font::bold));
    g.drawText("SAMPLE MAP", top.withTrimmedLeft(14).withWidth(150), juce::Justification::centredLeft);
    // Section panels on the right.
    auto right = getLocalBounds().withTrimmedTop(52).withTrimmedRight(8).removeFromRight(372).withHeight(420);
    g.setColour(colours::panel);
    g.fillRoundedRectangle(right.toFloat(), 6.0f);
}

void SampleMapEditor::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop(44).reduced(8, 8);
    top.removeFromLeft(150);
    kitBox.setBounds(top.removeFromLeft(190));
    top.removeFromLeft(8);
    addFolderBtn.setBounds(top.removeFromLeft(90));
    top.removeFromLeft(4);
    foldersBtn.setBounds(top.removeFromLeft(70));
    master.setBounds(top.removeFromRight(32).expanded(0, 4));
    top.removeFromRight(6);
    hoverToggle.setBounds(top.removeFromRight(130));
    top.removeFromLeft(10);
    statusLabel.setBounds(top);

    r.removeFromTop(8);
    auto mid = r.removeFromTop(420).reduced(8, 0);
    auto right = mid.removeFromRight(372).reduced(10, 8);
    mid.removeFromRight(8);
    map.setBounds(mid);

    // Filters
    search.setBounds(right.removeFromTop(24));
    right.removeFromTop(5);
    for (int row = 0; row < 2; ++row)
    {
        auto line = right.removeFromTop(20);
        const int w = line.getWidth() / 5;
        for (int i = 0; i < 5; ++i) catButtons[(size_t) (row * 5 + i)]->setBounds(line.removeFromLeft(w).reduced(1, 0));
        right.removeFromTop(3);
    }
    right.removeFromTop(6);

    // Selected pad
    auto titleRow = right.removeFromTop(22);
    padTitle.setBounds(titleRow.removeFromLeft(70));
    similarBtn.setBounds(titleRow.removeFromRight(100));
    auto knobRow = right.removeFromTop(78);
    const int kw = knobRow.getWidth() / 6;
    for (int k = 0; k < 6; ++k)
    {
        auto c = knobRow.removeFromLeft(kw);
        knobLabels[(size_t) k].setBounds(c.removeFromTop(14));
        knobs[(size_t) k].setBounds(c);
    }
    auto optRow = right.removeFromTop(24);
    chokeBox.setBounds(optRow.removeFromLeft(110));
    optRow.removeFromLeft(10);
    reverseToggle.setBounds(optRow.removeFromLeft(90));
    muteToggle.setBounds(optRow.removeFromLeft(80));
    right.removeFromTop(12);

    // Generator
    genTitle.setBounds(right.removeFromTop(20));
    auto genRow = right.removeFromTop(24);
    genCat.setBounds(genRow.removeFromLeft(120));
    genRow.removeFromLeft(10);
    genVarLabel.setBounds(genRow.removeFromLeft(56));
    genVar.setBounds(genRow);
    right.removeFromTop(5);
    auto genBtns = right.removeFromTop(26);
    const int gw = genBtns.getWidth() / 3;
    genNewBtn.setBounds(genBtns.removeFromLeft(gw).reduced(2, 0));
    genVaryBtn.setBounds(genBtns.removeFromLeft(gw).reduced(2, 0));
    genSaveBtn.setBounds(genBtns.reduced(2, 0));
    right.removeFromTop(14);

    // Kit
    auto kitRow = right.removeFromTop(26);
    const int kbw = kitRow.getWidth() / 3;
    randomKitBtn.setBounds(kitRow.removeFromLeft(kbw).reduced(2, 0));
    genKitBtn.setBounds(kitRow.removeFromLeft(kbw).reduced(2, 0));
    exportBtn.setBounds(kitRow.reduced(2, 0));

    // Pads
    r.removeFromTop(8);
    auto padRow = r.removeFromTop(104).reduced(8, 0);
    const int pw = padRow.getWidth() / kNumPads;
    for (int i = 0; i < kNumPads; ++i) pads[(size_t) i]->setBounds(padRow.removeFromLeft(pw).reduced(3, 0));

    // Sequencer
    r.removeFromTop(8);
    auto info = r.removeFromBottom(24).reduced(12, 2);
    infoLabel.setBounds(info);
    auto seq = r.reduced(8, 0);
    auto ctl = seq.removeFromTop(26);
    playBtn.setBounds(ctl.removeFromLeft(60));
    ctl.removeFromLeft(6);
    followToggle.setBounds(ctl.removeFromLeft(100));
    rateBox.setBounds(ctl.removeFromLeft(70));
    ctl.removeFromLeft(6);
    lengthBox.setBounds(ctl.removeFromLeft(90));
    ctl.removeFromLeft(10);
    swingLabel.setBounds(ctl.removeFromLeft(40));
    swing.setBounds(ctl.removeFromLeft(110));
    ctl.removeFromLeft(14);
    styleBox.setBounds(ctl.removeFromLeft(100));
    ctl.removeFromLeft(4);
    genPatBtn.setBounds(ctl.removeFromLeft(80));
    ctl.removeFromLeft(4);
    clearBtn.setBounds(ctl.removeFromLeft(60));
    dragMidiBtn.setBounds(ctl.removeFromRight(100));
    seq.removeFromTop(6);
    grid.setBounds(seq);
}
} // namespace sm
