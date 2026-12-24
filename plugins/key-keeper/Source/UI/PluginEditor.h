#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../PluginProcessor.h"

class KeyEditor : public juce::AudioProcessorEditor {
public:
    explicit KeyEditor(KeyProcessor&);
    ~KeyEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

    static constexpr int baseWidth = 920, baseHeight = 640;

private:
    class Look;
    class Content;
    std::unique_ptr<Look> look;
    std::unique_ptr<Content> content;
    std::unique_ptr<juce::TooltipWindow> tooltip;
};
