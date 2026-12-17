#pragma once
#include "PluginProcessor.h"

class TlLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

class TuningLabEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TuningLabEditor (TuningLabProcessor&);
    ~TuningLabEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int);
    void chooseScalaFile();

    struct Knob { juce::Slider s; juce::Label name, value; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void addKnob (Knob&, const juce::String& id, const juce::String& title, const juce::String& tip);
    void addCombo (juce::ComboBox&, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>&, const juce::String& id, const juce::String& tip);

    TuningLabProcessor& proc;
    TlLookAndFeel laf;
    Knob ref, fine, level;
    juce::ComboBox scaleBox, tonicBox, mappingBox, bendBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> scaleAtt, tonicAtt, mappingAtt, bendAtt;
    juce::ToggleButton previewBtn { "Preview synth" }, mpeBtn { "MPE output" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> previewAtt, mpeAtt;
    juce::TextButton loadScl { "Load .scl..." };
    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    juce::TooltipWindow tips { this, 600 };
    juce::Label help, status;
    juce::Rectangle<int> rulerArea;
    std::shared_ptr<juce::FileChooser> chooser;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TuningLabEditor)
};
