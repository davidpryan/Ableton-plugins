#pragma once
#include "PluginProcessor.h"

class CsLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CsLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return juce::FontOptions (juce::jmin (14.f, (float) b.getHeight() * 0.55f)); }
};

class ChipSynthEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ChipSynthEditor (ChipSynthProcessor&);
    ~ChipSynthEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int);

    struct Knob
    {
        juce::Slider s; juce::Label name, value;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct Toggle
    {
        juce::ToggleButton b;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
    };
    struct Combo
    {
        juce::ComboBox c; juce::Label name;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };
    struct Cell { Knob* knob = nullptr; Combo* combo = nullptr; Toggle* toggle = nullptr; int col = 0, row = 0, span = 1; };
    struct Section
    {
        juce::String title; juce::Colour colour; int cols = 1, rows = 2;
        std::vector<Cell> cells;
        juce::Rectangle<int> bounds;
    };

    Knob& knob (const char* id, const juce::String& title, const juce::String& tip, juce::Colour c);
    Toggle& toggle (const char* id, const juce::String& text, const juce::String& tip, juce::Colour c);
    Combo& combo (const char* id, const juce::String& title, const juce::String& tip);

    ChipSynthProcessor& proc;
    CsLookAndFeel laf;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Toggle>> toggles;
    std::vector<std::unique_ptr<Combo>> combos;
    std::vector<Section> rowA, rowB, rowC;

    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    juce::TooltipWindow tips { this, 600 };
    juce::Label help;
    juce::Rectangle<int> scopeArea;
    float mOut = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ChipSynthEditor)
};
