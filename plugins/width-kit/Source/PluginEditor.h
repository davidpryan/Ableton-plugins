#pragma once
#include "PluginProcessor.h"

class WkLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

class WidthKitEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit WidthKitEditor (WidthKitProcessor&);
    ~WidthKitEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int);

    struct Knob { juce::Slider s; juce::Label name, value; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void addKnob (Knob&, const juce::String& id, const juce::String& title, const juce::String& tip);

    WidthKitProcessor& proc;
    WkLookAndFeel laf;
    Knob amount, detune, haas, mid, side, widthLo, widthMid, widthHi, xLo, xHi, monoBelow, output;
    juce::ComboBox widenerBox, haasSideBox;
    juce::ToggleButton monoBtn { "Mono check" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> widenerAtt, haasSideAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> monoAtt;
    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    juce::TooltipWindow tips { this, 600 };
    juce::Label help;
    juce::Rectangle<int> scopeArea;
    int lastWidener = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WidthKitEditor)
};
