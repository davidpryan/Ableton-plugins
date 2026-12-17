// Sub Swell editor. All drawing is done in code; layout is designed at 1000x640 and scaled.
#pragma once
#include "../PluginProcessor.h"
#include "UIKit.h"

class SubSwellEditor : public juce::AudioProcessorEditor
{
public:
    explicit SubSwellEditor (SubSwellProcessor&);
    ~SubSwellEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
    void showSeqPage (bool show);                 // glide sequencer page (also used by the screenshot test)

    static constexpr int baseWidth = 1000, baseHeight = 640;

private:
    class Content;
    SubSwellProcessor& proc;
    ssui::SSLookAndFeel lnf;               // must outlive content
    std::unique_ptr<Content> content;
    juce::TooltipWindow tooltip;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SubSwellEditor)
};
