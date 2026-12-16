// Riff and Step editor. All drawing is done in code; layout is designed at 1180x760 and scaled uniformly.
#pragma once
#include "../PluginProcessor.h"
#include "UIKit.h"

class RiffStepEditor : public juce::AudioProcessorEditor,
                       public juce::DragAndDropContainer
{
public:
    explicit RiffStepEditor (RiffStepProcessor&);
    ~RiffStepEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int baseWidth = 1180, baseHeight = 760;

private:
    class Content;
    RiffStepProcessor& proc;
    rsui::RsLookAndFeel lnf;                // must outlive content
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltip;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RiffStepEditor)
};
