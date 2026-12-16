#pragma once
#include "../PluginProcessor.h"
#include <memory>

namespace gkui
{
class GlassLookAndFeel : public juce::LookAndFeel_V4
{
public:
    GlassLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (13.f); }
    juce::Font getLabelFont (juce::Label&) override { return juce::FontOptions (11.f); }
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
};

struct Knob : public juce::Component
{
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& title, float diameterScale = 1.f);
    void resized() override;
    juce::Slider slider;
    juce::Label title;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    float scale;
};

struct Choice : public juce::Component
{
    Choice (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
    void resized() override { box.setBounds (getLocalBounds()); }
    juce::ComboBox box;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
};

struct Toggle : public juce::ToggleButton
{
    Toggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& text);
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> attachment;
};

// Draws the signal flow of the selected FM algorithm.
class AlgoView : public juce::Component, private juce::Timer
{
public:
    explicit AlgoView (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    void timerCallback() override;
    juce::AudioProcessorValueTreeState& apvts;
    int shown = -1;
};

// Live ADSR curve for an operator (op >= 0) or the filter envelope (op = -1).
class EnvView : public juce::Component, private juce::Timer
{
public:
    EnvView (juce::AudioProcessorValueTreeState&, int op, juce::Colour);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    float read (const char* id) const;
    juce::AudioProcessorValueTreeState& apvts;
    int op; juce::Colour colour;
    float a = 0, d = 0, s = 0, r = 0;
};

struct Meter : public juce::Component
{
    explicit Meter (GlassKeysProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    GlassKeysProcessor& proc;
    float l = 0, r = 0;
};
} // namespace gkui

class GlassKeysEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GlassKeysEditor (GlassKeysProcessor&);
    ~GlassKeysEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Content;
    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int delta);
    GlassKeysProcessor& proc;
    gkui::GlassLookAndFeel laf;
    std::unique_ptr<Content> content;
    std::shared_ptr<juce::FileChooser> chooser;
    juce::Array<juce::File> userFiles;
    juce::String lastShownName;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlassKeysEditor)
};
