#pragma once
#include "PluginProcessor.h"

class MlLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

class ModLabEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ModLabEditor (ModLabProcessor&);
    ~ModLabEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int);

    struct Knob { juce::Slider s; juce::Label name, value; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void addKnob (Knob&, const juce::String& id, const juce::String& title, const juce::String& tip);

    ModLabProcessor& proc;
    MlLookAndFeel laf;
    Knob rate, depth, mix, feedback, delay, freq, stereo, stages, tone, output;
    juce::ComboBox modeBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt;
    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    juce::TooltipWindow tips { this, 600 };
    juce::Label help;
    juce::Rectangle<int> scopeArea;
    int lastMode = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModLabEditor)
};
