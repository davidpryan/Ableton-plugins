#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <memory>

class ProgressionProcessor;

class ProgressionEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer {
public:
    explicit ProgressionEditor(ProgressionProcessor&);
    ~ProgressionEditor() override;
    void resized() override;
    void paint(juce::Graphics&) override;
    struct Content;
private:
    std::unique_ptr<juce::LookAndFeel_V4> look;
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltips { this, 600 };
};
