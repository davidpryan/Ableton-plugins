// Drift Generator editor. All drawing is done in code; layout is designed at 1100x752 and scaled uniformly.
#pragma once
#include "../PluginProcessor.h"
#include "UIKit.h"

class DriftEditor : public juce::AudioProcessorEditor,
                    public juce::DragAndDropContainer
{
public:
    explicit DriftEditor (DriftProcessor&);
    ~DriftEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int baseWidth = 1100, baseHeight = 752;

private:
    class Content;
    DriftProcessor& proc;
    dgui::DgLookAndFeel lnf;                // must outlive content
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltip;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DriftEditor)
};
