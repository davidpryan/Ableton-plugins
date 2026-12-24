// Kit Stepper editor. All drawing is done in code; laid out at 1120 x 700 and scaled.
#pragma once
#include "../PluginProcessor.h"
#include <memory>

class KitStepperEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer
{
public:
    explicit KitStepperEditor(KitStepperProcessor&);
    ~KitStepperEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;
    static constexpr int baseWidth = 1120, baseHeight = 700;

private:
    class Content;
    std::unique_ptr<juce::LookAndFeel_V4> lnf; // must outlive content
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltip;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KitStepperEditor)
};
