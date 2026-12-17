#pragma once
#include "PluginProcessor.h"

class MelodyView; class FitView; class RhymeView;

class PadEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PadEditor (PadProcessor&);
    ~PadEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void stepPreset (int);
    void pullLyrics (bool keepCaret);
    int caretLine() const;

    PadProcessor& proc;
    juce::TextEditor lyricBox, queryBox;
    juce::TextButton captureBtn { "Capture melody" }, clearBtn { "Clear melody" }, prev { "<" }, next { ">" };
    juce::ComboBox presetBox, gridBox, rhymeBox;
    juce::ToggleButton rankBtn { "Rank by fit" };
    juce::Slider bpbSlider, gapSlider;
    juce::Label bpbLabel { {}, "Beats/bar" }, gapLabel { {}, "Phrase gap" }, gridLabel { {}, "Quantise" }, rhymeLabel { {}, "Rhymes" }, queryLabel { {}, "Find rhymes for" };
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::vector<std::unique_ptr<SA>> sliderAtts; std::vector<std::unique_ptr<BA>> buttonAtts; std::vector<std::unique_ptr<CA>> comboAtts;
    std::unique_ptr<MelodyView> melodyView; std::unique_ptr<FitView> fitView; std::unique_ptr<RhymeView> rhymeView;
    int lastChange = -1, lastPreset = -1, lastCaretLine = -1, lastBpb = -1, lastRhyme = -1;
    float lastGap = -1.f; bool lastRank = false, internalEdit = false;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PadEditor)
};
