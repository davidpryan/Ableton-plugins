#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../PluginProcessor.h"
#include "LookAndFeel.h"
#include "Views.h"

class SeedSynthEditor : public juce::AudioProcessorEditor,
                        public juce::FileDragAndDropTarget,
                        private juce::ChangeListener,
                        private juce::Timer
{
public:
    explicit SeedSynthEditor(SeedSynthProcessor&);
    ~SeedSynthEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

    bool isInterestedInFileDrag(const juce::StringArray& files) override;
    void fileDragEnter(const juce::StringArray&, int, int) override { matchPanel.setDragHover(true); }
    void fileDragExit(const juce::StringArray&) override { matchPanel.setDragHover(false); }
    void filesDropped(const juce::StringArray& files, int, int) override;

private:
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refresh(); }
    void timerCallback() override;
    void refresh();
    void rebuildPresetMenu();

    SeedSynthProcessor& proc;
    seed::ui::SeedLookAndFeel lnf;
    seed::ui::GardenView garden;
    seed::ui::DnaView dna;
    seed::ui::MatchPanel matchPanel;
    juce::MidiKeyboardComponent keyboard;
    juce::TooltipWindow tooltips { this, 600 };

    juce::ComboBox presetBox;
    juce::TextButton saveButton { "Save" }, loadButton { "Load" }, undoButton { "Undo" }, redoButton { "Redo" };
    juce::TextButton tonalButton { "Tonal" };
    juce::TextButton plantButton { "Plant" }, branchesButton { "New Branches" }, crossButton { "Crossbreed" },
        randomButton { "Random Seed" }, auditionButton { "Audition" };
    juce::Slider mutation, volume;
    juce::Label mutationLabel, volumeLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> volumeAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> tonalAttach;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Array<juce::File> userFiles;
    bool wasMatching = false;
    int ticks = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SeedSynthEditor)
};
