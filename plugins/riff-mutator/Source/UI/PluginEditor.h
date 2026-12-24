#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <memory>
#include "../PluginProcessor.h"

class MutatorView;

class MutatorEditor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer {
public:
    explicit MutatorEditor(MutatorProcessor&);
    ~MutatorEditor() override;
    void resized() override;

private:
    std::unique_ptr<juce::LookAndFeel_V4> look;
    std::unique_ptr<MutatorView> view;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MutatorEditor)
};
