#pragma once
#include "PluginProcessor.h"

class LelLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

class LowEndLabEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit LowEndLabEditor (LowEndLabProcessor&);
    ~LowEndLabEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int);
    void updateTuning();
    juce::String verdict() const;

    struct Knob { juce::Slider s; juce::Label name, value; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void addKnob (Knob&, const juce::String& id, const juce::String& title, const juce::String& tip);

    LowEndLabProcessor& proc;
    LelLookAndFeel laf;
    Knob monoFreq, monoAmt, harmMix, harmDrive, harmFreq, harmTone, rumbleMix, rumbleDecay, rumbleFreq, rumbleDuck, output;
    juce::ComboBox typeBox, keyBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> typeAtt, keyAtt;
    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" }, capture { "Capture kick" }, clearRef { "Clear" };
    juce::TooltipWindow tips { this, 600 };
    juce::Label help, keyLabel, typeLabel;
    juce::Rectangle<int> tunePanel, meterArea;

    // tuning readout state
    float detHz = 0.f, shownHz = 0.f, kickHz = 0.f, levelDb = -90.f;
    int holdFrames = 0, tick = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowEndLabEditor)
};
