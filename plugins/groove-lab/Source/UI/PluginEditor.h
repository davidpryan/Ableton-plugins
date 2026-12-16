// Groove Lab editor. All drawing is done in code; layout is designed at 1000x640 and scaled.
#pragma once
#include "../PluginProcessor.h"
#include "UIKit.h"

class GrooveLabEditor : public juce::AudioProcessorEditor,
                        public juce::DragAndDropContainer
{
public:
    explicit GrooveLabEditor (GrooveLabProcessor&);
    ~GrooveLabEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int baseWidth = 1000, baseHeight = 640;

private:
    class Content;
    GrooveLabProcessor& proc;
    glui::GLLookAndFeel lnf;               // must outlive content
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltip;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GrooveLabEditor)
};
