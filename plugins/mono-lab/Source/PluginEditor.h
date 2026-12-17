#pragma once
#include "PluginProcessor.h"

class MlLookAndFeel : public juce::LookAndFeel_V4
{
public:
    MlLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return juce::FontOptions (juce::jmin (14.f, (float) b.getHeight() * 0.55f)); }
};

// 16-step grid: drag a step's note up or down, click GATE / ACCENT / SLIDE to toggle.
class StepGrid : public juce::Component
{
public:
    explicit StepGrid (MonoLabProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    void refresh (int step, int length);
    float scale = 1.f;

private:
    juce::Rectangle<float> noteArea() const;
    int stepAt (float x) const;
    int noteAtY (float y) const;
    MonoLabProcessor& proc;
    int playing = -1, len = 16, dragStep = -1, dragRow = -1;
    bool dragValue = false;
};

class MonoLabEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit MonoLabEditor (MonoLabProcessor&);
    ~MonoLabEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int);
    void randomPattern();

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
        juce::String title; juce::Colour colour; int cols = 1;
        std::vector<Cell> cells;
        juce::Rectangle<int> bounds;
    };

    Knob& knob (const char* id, const juce::String& title, const juce::String& tip, juce::Colour c);
    Toggle& toggle (const char* id, const juce::String& text, const juce::String& tip, juce::Colour c);
    Combo& combo (const char* id, const juce::String& title, const juce::String& tip);

    MonoLabProcessor& proc;
    MlLookAndFeel laf;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Toggle>> toggles;
    std::vector<std::unique_ptr<Combo>> combos;
    std::vector<Section> rowA, rowB;
    StepGrid grid;
    juce::TextButton randomBtn { "Random" }, clearBtn { "Clear" }, leftBtn { "<<" }, rightBtn { ">>" }, upBtn { "Oct +" }, downBtn { "Oct -" };

    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    juce::TooltipWindow tips { this, 600 };
    juce::Label help;
    juce::Rectangle<int> curveArea, seqArea;
    float mOut = 0;
    juce::Random rng;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MonoLabEditor)
};
