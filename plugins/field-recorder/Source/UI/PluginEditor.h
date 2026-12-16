#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../PluginProcessor.h"

class FrLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (13.f); }
};

class FieldRecorderEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FieldRecorderEditor (FieldRecorderProcessor&);
    ~FieldRecorderEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider s;
        juce::Label name, value;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct Choice
    {
        juce::ComboBox box;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };
    struct Panel { const char* title; juce::Colour colour; int levelIdx; juce::Rectangle<int> area; std::vector<int> knobs; int choice; };

    void timerCallback() override;
    void addKnob (int paramIndex, const juce::String& title, const juce::String& tip);
    void addChoice (int paramIndex);
    void showPresetMenu();
    void stepPreset (int delta);
    void askSavePreset();
    void updatePresetLabel();

    FieldRecorderProcessor& proc;
    FrLookAndFeel laf;
    Knob knobs[fr::kNumParams];
    bool hasKnob[fr::kNumParams] = {};
    Choice surface, humFreq;
    juce::TextButton presetButton, prevButton { "<" }, nextButton { ">" }, saveButton { "Save" }, diceButton { "New Take" };
    juce::TooltipWindow tooltip { this, 600 };
    std::vector<Panel> panels;
    juce::Rectangle<int> masterArea;
    float meters[4] = { 0, 0, 0, 0 }, master = 0.f;
    juce::StringArray userList;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FieldRecorderEditor)
};
