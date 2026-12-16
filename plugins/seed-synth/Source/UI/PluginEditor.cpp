#include "PluginEditor.h"

using namespace seed;
using namespace seed::ui;

namespace
{
juce::Font font(float h, bool bold = false) { return juce::Font(juce::FontOptions(h, bold ? juce::Font::bold : juce::Font::plain)); }
constexpr int kW = 1060, kH = 700;
} // namespace

SeedSynthEditor::SeedSynthEditor(SeedSynthProcessor& p)
    : AudioProcessorEditor(&p), proc(p), garden(p), dna(p), matchPanel(p),
      keyboard(p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel(&lnf);
    addAndMakeVisible(garden);
    addAndMakeVisible(dna);
    addAndMakeVisible(matchPanel);
    addAndMakeVisible(keyboard);
    keyboard.setAvailableRange(24, 108);
    keyboard.setLowestVisibleKey(36);
    keyboard.setOctaveForMiddleC(3); // Live's names: C3 = MIDI 60

    addAndMakeVisible(presetBox);
    presetBox.setTextWhenNothingSelected("Presets");
    presetBox.onChange = [this] {
        const int id = presetBox.getSelectedId();
        if (id <= 0) return;
        if (id < 1000) proc.applyFactoryPreset(id - 1);
        else if (juce::isPositiveAndBelow(id - 1000, userFiles.size())) proc.loadUserPreset(userFiles[id - 1000]);
        proc.previewNode();
        refresh();
    };

    for (auto* b : { &saveButton, &loadButton, &undoButton, &redoButton, &tonalButton, &plantButton, &branchesButton,
                     &crossButton, &randomButton, &auditionButton })
        addAndMakeVisible(*b);

    saveButton.setTooltip("Save the current sound as a user preset");
    loadButton.setTooltip("Load a user preset file");
    undoButton.setTooltip("Go back a generation");
    redoButton.setTooltip("Go forward a generation");
    tonalButton.setTooltip("On: oscillators snap to musical intervals. Off: free, inharmonic tuning (bells, metal, noise).");
    plantButton.setTooltip("Make the current sound the new seed and grow 8 new branches from it");
    branchesButton.setTooltip("Keep the seed, grow 8 different branches");
    crossButton.setTooltip("Breed the selected pod with the partner you shift-clicked into a new seed");
    randomButton.setTooltip("Plant a random seed (locked groups stay as they are)");
    auditionButton.setTooltip("Play a short note when you click a pod");

    saveButton.onClick = [this] {
        auto dir = SeedSynthProcessor::userPresetDirectory();
        dir.createDirectory();
        chooser = std::make_unique<juce::FileChooser>("Save preset", dir.getChildFile(proc.getPresetName() + ".seedpreset"), "*.seedpreset");
        chooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting,
                             [this](const juce::FileChooser& fc) {
                                 auto f = fc.getResult();
                                 if (f != juce::File()) proc.saveUserPreset(f.withFileExtension("seedpreset"));
                                 rebuildPresetMenu();
                             });
    };
    loadButton.onClick = [this] {
        chooser = std::make_unique<juce::FileChooser>("Load preset", SeedSynthProcessor::userPresetDirectory(), "*.seedpreset");
        chooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                             [this](const juce::FileChooser& fc) {
                                 if (fc.getResult().existsAsFile()) proc.loadUserPreset(fc.getResult());
                             });
    };
    undoButton.onClick = [this] { proc.undo(); };
    redoButton.onClick = [this] { proc.redo(); };
    tonalButton.setClickingTogglesState(true);
    tonalAttach = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(proc.apvts, "tonal", tonalButton);

    plantButton.onClick = [this] { proc.plantCurrent(); garden.clearPartner(); };
    branchesButton.onClick = [this] { proc.newBranches(); };
    crossButton.onClick = [this] {
        if (garden.getPartner() != -2 && garden.getPartner() != proc.getSelected())
        {
            proc.crossbreed(proc.getSelected(), garden.getPartner());
            garden.clearPartner();
            proc.previewNode();
        }
    };
    randomButton.onClick = [this] { proc.randomSeed(); garden.clearPartner(); proc.previewNode(); };
    auditionButton.setClickingTogglesState(true);
    auditionButton.setToggleState(proc.auditionOnClick, juce::dontSendNotification);
    auditionButton.onClick = [this] { proc.auditionOnClick = auditionButton.getToggleState(); };

    for (auto* s : { &mutation, &volume })
    {
        s->setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        s->setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        addAndMakeVisible(*s);
    }
    mutation.setRange(0.0, 1.0);
    mutation.setValue(proc.getGarden().getMutation(), juce::dontSendNotification);
    mutation.setTooltip("Mutation: how different new branches are from the seed");
    mutation.onValueChange = [this] { proc.setMutation((float) mutation.getValue()); };
    mutation.onDragEnd = [this] { proc.newBranches(); };
    volume.setTooltip("Output volume");
    volumeAttach = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(proc.apvts, "volume", volume);
    for (auto* l : { &mutationLabel, &volumeLabel })
    {
        l->setFont(font(11.0f));
        l->setColour(juce::Label::textColourId, Colours::textDim);
        l->setJustificationType(juce::Justification::centred);
        addAndMakeVisible(*l);
    }
    mutationLabel.setText("Mutation", juce::dontSendNotification);
    volumeLabel.setText("Volume", juce::dontSendNotification);

    rebuildPresetMenu();
    proc.addChangeListener(this);
    setSize(kW, kH);
    refresh();
    startTimerHz(30);
}

SeedSynthEditor::~SeedSynthEditor()
{
    stopTimer();
    proc.removeChangeListener(this);
    setLookAndFeel(nullptr);
}

void SeedSynthEditor::rebuildPresetMenu()
{
    presetBox.clear(juce::dontSendNotification);
    auto* menu = presetBox.getRootMenu();
    const auto& presets = factoryPresets();
    std::string cat;
    for (size_t i = 0; i < presets.size(); ++i)
    {
        if (presets[i].category != cat)
        {
            cat = presets[i].category;
            menu->addSectionHeader(cat);
        }
        menu->addItem((int) i + 1, presets[i].name);
    }
    userFiles = proc.userPresetFiles();
    if (!userFiles.isEmpty())
    {
        menu->addSectionHeader("User");
        for (int i = 0; i < userFiles.size(); ++i) menu->addItem(1000 + i, userFiles[i].getFileNameWithoutExtension());
    }
    presetBox.setText(proc.getPresetName(), juce::dontSendNotification);
}

void SeedSynthEditor::refresh()
{
    presetBox.setText(proc.getPresetName(), juce::dontSendNotification);
    undoButton.setEnabled(proc.getGarden().canUndo());
    redoButton.setEnabled(proc.getGarden().canRedo());
    crossButton.setEnabled(garden.getPartner() != -2 && garden.getPartner() != proc.getSelected());
    if (!mutation.isMouseButtonDown()) mutation.setValue(proc.getGarden().getMutation(), juce::dontSendNotification);
    matchPanel.refresh();
    garden.repaint();
    dna.repaint();
}

void SeedSynthEditor::timerCallback()
{
    garden.tick(juce::jlimit(0.0f, 1.0f, proc.getOutputLevel() * 2.0f));
    crossButton.setEnabled(garden.getPartner() != -2 && garden.getPartner() != proc.getSelected());
    const bool matching = proc.isMatching();
    if (matching || matching != wasMatching) matchPanel.refresh();
    wasMatching = matching;
    if (++ticks % 6 == 0) dna.repaint(); // follows host automation
}

bool SeedSynthEditor::isInterestedInFileDrag(const juce::StringArray& files)
{
    for (auto& f : files)
    {
        const auto ext = juce::File(f).getFileExtension().toLowerCase();
        if (ext == ".wav" || ext == ".aif" || ext == ".aiff" || ext == ".flac" || ext == ".ogg") return true;
    }
    return false;
}

void SeedSynthEditor::filesDropped(const juce::StringArray& files, int, int)
{
    matchPanel.setDragHover(false);
    for (auto& f : files)
        if (isInterestedInFileDrag(juce::StringArray(f))) { matchPanel.loadFile(juce::File(f)); break; }
}

void SeedSynthEditor::paint(juce::Graphics& g)
{
    g.fillAll(Colours::bg);
    auto top = getLocalBounds().removeFromTop(52).reduced(14, 0);
    // logo: a sprouting seed
    auto logo = top.removeFromLeft(34).toFloat().withSizeKeepingCentre(26, 26);
    g.setColour(Colours::leaf);
    g.fillEllipse(logo.withTrimmedTop(12).reduced(2, 0));
    juce::Path sprout;
    sprout.startNewSubPath(logo.getCentreX(), logo.getY() + 13);
    sprout.quadraticTo(logo.getCentreX() - 1, logo.getY() + 5, logo.getCentreX() + 6, logo.getY() + 2);
    g.strokePath(sprout, juce::PathStrokeType(2.0f));
    g.fillEllipse(logo.getCentreX() + 2, logo.getY() - 1, 8, 5);
    g.setColour(Colours::text);
    g.setFont(font(19.0f, true));
    g.drawText("SEED SYNTH", top.removeFromLeft(130), juce::Justification::centredLeft);
}

void SeedSynthEditor::resized()
{
    auto r = getLocalBounds();
    auto top = r.removeFromTop(52).reduced(14, 10);
    top.removeFromLeft(34 + 130);
    presetBox.setBounds(top.removeFromLeft(230));
    top.removeFromLeft(8);
    saveButton.setBounds(top.removeFromLeft(56));
    top.removeFromLeft(6);
    loadButton.setBounds(top.removeFromLeft(56));
    top.removeFromLeft(18);
    undoButton.setBounds(top.removeFromLeft(58));
    top.removeFromLeft(6);
    redoButton.setBounds(top.removeFromLeft(58));

    auto volArea = top.removeFromRight(110);
    volume.setBounds(volArea.removeFromLeft(40).expanded(0, 6));
    volumeLabel.setBounds(volArea);
    top.removeFromRight(12);
    tonalButton.setBounds(top.removeFromRight(70));

    keyboard.setBounds(r.removeFromBottom(78).reduced(14, 6));
    keyboard.setKeyWidth((float) keyboard.getWidth() / 50.0f);
    r.reduce(14, 4);
    auto right = r.removeFromRight(430);
    r.removeFromRight(12);
    auto actions = r.removeFromBottom(54);
    garden.setBounds(r.withTrimmedBottom(6));

    actions.reduce(0, 8);
    plantButton.setBounds(actions.removeFromLeft(70));
    actions.removeFromLeft(6);
    branchesButton.setBounds(actions.removeFromLeft(110));
    actions.removeFromLeft(6);
    crossButton.setBounds(actions.removeFromLeft(96));
    actions.removeFromLeft(6);
    randomButton.setBounds(actions.removeFromLeft(104));
    auditionButton.setBounds(actions.removeFromRight(82));
    actions.removeFromRight(10);
    auto mutArea = actions.removeFromRight(110);
    mutation.setBounds(mutArea.removeFromLeft(44).expanded(0, 6));
    mutationLabel.setBounds(mutArea);

    dna.setBounds(right.removeFromTop(300));
    right.removeFromTop(10);
    matchPanel.setBounds(right);
}
