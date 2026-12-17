#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include <vector>
#include "PluginProcessor.h"
#include "LookAndFeel.h"
#include "Widgets.h"
#include "Visualizer.h"

class GranularMistAudioProcessorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GranularMistAudioProcessorEditor (GranularMistAudioProcessor&);
    ~GranularMistAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using Knob = mist::ui::Knob;
    using Panel = mist::ui::Panel;

    void timerCallback() override;
    void setPage (int mode);
    void setPageVisibility();
    std::vector<mist::ui::Panel*> visiblePanels() const;
    void showPresetMenu();
    void promptSave();
    void launchSampleChooser();
    void updateHeader();
    juce::Rectangle<int> sc (float x, float y, float w, float h) const;
    juce::String findTip() const;

    Knob* addKnob (Panel& p, const char* id, const juce::String& label, int col, int row, int span = 1);
    mist::ui::Combo* addCombo (Panel& p, const char* id, const juce::String& label, int col, int row, int span = 1);
    mist::ui::Toggle* addToggle (Panel& p, const char* id, const juce::String& label, int col, int row, int span = 1, bool big = false);
    Panel* addPanel (std::vector<Panel*>& page, const juce::String& title, juce::Colour c, int cols, int rows);
    juce::TextButton* addButton (const juce::String& text, const juce::String& tip);

    GranularMistAudioProcessor& proc;
    mist::ui::MistLookAndFeel laf;
    juce::ComponentBoundsConstrainer constrainer;
    juce::TooltipWindow tooltip { this, 500 };

    // header
    juce::TextButton *prevBtn = nullptr, *nextBtn = nullptr, *saveBtn = nullptr, *presetBtn = nullptr, *abBtn = nullptr, *copyBtn = nullptr,
                     *undoBtn = nullptr, *redoBtn = nullptr, *helpBtn = nullptr, *loadBtn = nullptr;
    std::vector<juce::TextButton*> modeBtns, storeBtns;
    std::unique_ptr<juce::ParameterAttachment> modeAttach;

    std::vector<std::unique_ptr<juce::Component>> owned;
    std::vector<std::pair<Knob*, int>> knobs;            // knob + ParamDef index, for the morph arcs
    std::vector<Panel*> pages[3];
    Panel* outputPanel = nullptr;
    std::unique_ptr<mist::ui::Visualizer> visualizer;
    std::unique_ptr<mist::ui::MorphPad> pad;
    mist::ui::Toggle* morphToggle = nullptr;
    Panel *grainFxPanel = nullptr, *fragPanel = nullptr;     // share the right-hand slot of the Cloud page
    juce::TextButton *fxTab = nullptr, *seqTab = nullptr;
    bool cloudSeqView = false;

    int currentPage = -1;
    bool helpOn = true;
    juce::String helpText;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GranularMistAudioProcessorEditor)
};
