#pragma once
#include "PluginProcessor.h"

class RiLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

class RiserImpactEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RiserImpactEditor (RiserImpactProcessor&);
    ~RiserImpactEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int);

    struct Knob { juce::Slider s; juce::Label name, value; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void addKnob (Knob&, const juce::String& id, const juce::String& title, const juce::String& tip);

    RiserImpactProcessor& proc;
    RiLookAndFeel laf;
    Knob length, tension, curve, tone, noise, cutLo, cutHi, reso, width, drive, detune, sub, decay, input, revMix, revSize, output;
    juce::ComboBox modeBox, barsBox;
    juce::ToggleButton syncBtn { "Sync" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> modeAtt, barsAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncAtt;
    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" }, fireBtn { "FIRE" };
    juce::TooltipWindow tips { this, 600 };
    juce::Label help;
    juce::Rectangle<int> scopeArea;
    int lastMode = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RiserImpactEditor)
};
