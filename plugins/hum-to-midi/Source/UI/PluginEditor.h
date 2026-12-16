// Hum to MIDI - editor.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "../PluginProcessor.h"

class HumToMidiEditor : public juce::AudioProcessorEditor,
                        public juce::DragAndDropContainer,
                        private juce::Timer {
public:
    explicit HumToMidiEditor(HumToMidiProcessor&);
    ~HumToMidiEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    struct Impl;
    std::unique_ptr<Impl> impl;
    HumToMidiProcessor& proc;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HumToMidiEditor)
};
