#pragma once
#include "PluginProcessor.h"

class AlignEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit AlignEditor (AlignProcessor&);
    ~AlignEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void panel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title) const;
    void paintPhase (juce::Graphics&);
    void paintTiming (juce::Graphics&);
    void drawCorrelation (juce::Graphics&, juce::Rectangle<int>);
    void drawWaves (juce::Graphics&, juce::Rectangle<int>);
    void drawLive (juce::Graphics&, juce::Rectangle<int>);
    void drawResult (juce::Graphics&, juce::Rectangle<int>);
    void drawAllpass (juce::Graphics&, juce::Rectangle<int>);
    void drawOffsets (juce::Graphics&, juce::Rectangle<int>);
    void drawEnvelopes (juce::Graphics&, juce::Rectangle<int>);
    void drawStatus (juce::Graphics&, juce::Rectangle<int>);
    void showForMode (int mode);

    AlignProcessor& proc;
    juce::ComboBox mode, listen;
    juce::TextButton analyse { "Analyze" };
    juce::ToggleButton bypass { "Bypass" }, polarity { "Polarity invert" }, apOn { "Allpass" };
    juce::Slider shift, apFreq, apQ, strength, maxShift, response, trim;
    juce::Label shiftL, apFreqL, apQL, strengthL, maxShiftL, responseL, trimL;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<CA> modeA, listenA;
    std::unique_ptr<BA> bypassA, polarityA, apOnA;
    std::unique_ptr<SA> shiftA, apFreqA, apQA, strengthA, maxShiftA, responseA, trimA;
    juce::Rectangle<int> left1, left2, left3, right1, right2, apPlot, tipArea;
    int shownMode = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AlignEditor)
};
