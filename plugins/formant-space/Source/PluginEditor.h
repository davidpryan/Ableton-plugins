#pragma once
#include "PluginProcessor.h"

class FsLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
};

class FormantSpaceEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FormantSpaceEditor (FormantSpaceProcessor&);
    ~FormantSpaceEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    juce::String valueText (const juce::String& id) const;
    juce::Rectangle<int> meterArea;
    juce::String shownPresetName;
    void refreshPresetMenu();
    void stepPreset (int);

    struct Knob { juce::Slider s; juce::Label name, value; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void addKnob (Knob&, const juce::String& id, const juce::String& title, const juce::String& tip, int style = 0);

    FormantSpaceProcessor& proc;
    FsLookAndFeel laf;
    Knob depth, formant, mix, size, decay, damping, lowcut, predelay, width, output;
    juce::ToggleButton link { "Depth Link" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> linkAtt;
    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    juce::TooltipWindow tips { this, 600 };
    juce::Label help;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FormantSpaceEditor)
};
