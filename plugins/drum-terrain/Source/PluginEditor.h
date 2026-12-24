#pragma once
#include "PluginProcessor.h"
#include <juce_gui_extra/juce_gui_extra.h>
#include <memory>

class DrumTerrainEditor : public juce::AudioProcessorEditor {
public:
    explicit DrumTerrainEditor(DrumTerrainProcessor&);
    ~DrumTerrainEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    bool keyPressed(const juce::KeyPress&) override;

private:
    class Content;
    DrumTerrainProcessor& proc;
    juce::LookAndFeel_V4 look;
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltips { this, 600 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrumTerrainEditor)
};
