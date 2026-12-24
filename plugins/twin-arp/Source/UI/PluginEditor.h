// Twin Arp editor. Drawn in code at 1080x724 and scaled uniformly.
#pragma once
#include "../PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>

class TwinEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer {
public:
    explicit TwinEditor(TwinProcessor&);
    ~TwinEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth = 1080, baseHeight = 724;

private:
    class Look;
    class Content;
    std::unique_ptr<Look> look;            // must outlive content
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tooltip;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TwinEditor)
};
