#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../PluginProcessor.h"
#include "StackGrid.h"

class StackRollEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit StackRollEditor (StackRollProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    ~StackRollEditor() override { stopTimer(); }

private:
    void timerCallback() override { repaint (0, kTop, kGutter, getHeight()); }
    static constexpr int kGutter = 124, kTop = 46, kPad = 10, kBottom = 22;

    StackRollProcessor& proc;
    StackGrid grid;

    juce::TextButton playButton { "Play" }, clearButton { "Clear all" };
    juce::ToggleButton previewToggle { "Preview sound" };
    juce::ComboBox barsBox, gridBox, tracksBox;
    juce::Label barsLbl { {}, "Bars" }, gridLbl { {}, "Grid" }, tracksLbl { {}, "Tracks" }, bpmLbl { {}, "BPM" };
    juce::Slider bpm;

    struct Lane
    {
        juce::ToggleButton mute { "M" }, solo { "S" };
        juce::TextButton up { juce::String::fromUTF8 ("\xe2\x96\xb2") }, down { juce::String::fromUTF8 ("\xe2\x96\xbc") };
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> muteA, soloA;
    };
    std::array<Lane, stackroll::kMaxTracks> lanes;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> barsA, gridA, tracksA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> previewA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> bpmA;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StackRollEditor)
};
