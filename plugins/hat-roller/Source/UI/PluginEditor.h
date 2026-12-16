// Hat Roller editor. All drawing is done in code; layout is designed at 960x600 and scaled.
#pragma once
#include "../PluginProcessor.h"
#include "UIKit.h"

class HatRollerEditor : public juce::AudioProcessorEditor,
                        public juce::DragAndDropContainer
{
public:
    explicit HatRollerEditor (HatRollerProcessor&);
    ~HatRollerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    static constexpr int baseWidth = 960, baseHeight = 600;

private:
    class Content;
    HatRollerProcessor& proc;
    hrui::HatLookAndFeel lnf;               // must outlive content
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltip;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HatRollerEditor)
};
