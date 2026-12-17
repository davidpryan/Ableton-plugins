#pragma once
#include "PluginProcessor.h"

class UwLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

class UnderwaterEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit UnderwaterEditor (UnderwaterProcessor&);
    ~UnderwaterEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    juce::String shownPresetName;
    void refreshPresetMenu();
    void stepPreset (int);

    struct Knob { juce::Slider s; juce::Label name, value; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void addKnob (Knob&, const juce::String& id, const juce::String& title, const juce::String& tip);

    UnderwaterProcessor& proc;
    UwLookAndFeel laf;
    Knob depth, current, turbulence, wobble, resonance, tone, width, mix, smear, output, speed, space, decay, grit;
    juce::ComboBox modeBox; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt;
    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    juce::TooltipWindow tips { this, 600 };
    juce::Label help;
    juce::Rectangle<int> display;
    float t = 0.f, smoothLevel = 0.f, smoothFc = 3500.f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UnderwaterEditor)
};
