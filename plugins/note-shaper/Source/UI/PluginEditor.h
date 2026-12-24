// Note Shaper editor. Drawn in code at 960x660 and scaled uniformly.
#pragma once
#include "../PluginProcessor.h"
#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>

class ShaperEditor : public juce::AudioProcessorEditor {
public:
    explicit ShaperEditor(ShaperProcessor&);
    ~ShaperEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth = 960, baseHeight = 660;

private:
    class Look;
    class Content;
    std::unique_ptr<Look> look;            // must outlive content
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tooltip;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ShaperEditor)
};
