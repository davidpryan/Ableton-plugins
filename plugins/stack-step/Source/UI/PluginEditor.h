#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>
#include "../PluginProcessor.h"

class StackView;

class StackEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer {
public:
    explicit StackEditor(StackProcessor&);
    ~StackEditor() override;
    void resized() override;

private:
    std::unique_ptr<juce::LookAndFeel_V4> look;
    std::unique_ptr<StackView> view;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StackEditor)
};
