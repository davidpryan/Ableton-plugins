#pragma once
#include "PluginProcessor.h"

namespace tideui
{
struct Palette
{
    static juce::Colour bg()      { return juce::Colour (0xff0a1018); }
    static juce::Colour panel()   { return juce::Colour (0xff121c2a); }
    static juce::Colour panel2()  { return juce::Colour (0xff18263a); }
    static juce::Colour edge()    { return juce::Colour (0xff25384f); }
    static juce::Colour teal()    { return juce::Colour (0xff2dd4bf); }
    static juce::Colour red()     { return juce::Colour (0xffef4444); }
    static juce::Colour amber()   { return juce::Colour (0xfff59e0b); }
    static juce::Colour text()    { return juce::Colour (0xffd7e3f1); }
    static juce::Colour dim()     { return juce::Colour (0xff7d92aa); }
};

class TideLookAndFeel : public juce::LookAndFeel_V4
{
public:
    TideLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (13.f)); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (12.5f, juce::Font::bold)); }
};

// a button that pulses a (host-automatable) boolean parameter: 1 for a moment, then back to 0
class TriggerButton : public juce::TextButton, private juce::Timer
{
public:
    TriggerButton (juce::RangedAudioParameter& p, const juce::String& text);
    void clicked() override;
    juce::Colour tint { Palette::teal() };
    bool filled = false;
private:
    void timerCallback() override;
    juce::RangedAudioParameter& param;
};
} // namespace tideui

class TrackStrip;

class TideLooperEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TideLooperEditor (TideLooperProcessor&);
    ~TideLooperEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetMenu();
    void choosePreset (int menuId);
    void stepPreset (int delta);
    void savePresetDialog();

    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    struct Combo { juce::ComboBox c; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> a; };
    struct Toggle { juce::ToggleButton b; std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> a; };
    Knob& addKnob (const juce::String& id, const juce::String& label);
    Combo& addCombo (const juce::String& id, const juce::String& label);

    TideLooperProcessor& proc;
    tideui::TideLookAndFeel laf;
    std::vector<std::unique_ptr<TrackStrip>> strips;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Combo>> combos;
    std::vector<std::unique_ptr<tideui::TriggerButton>> triggers;
    Toggle countIn, monitor;
    juce::Label countInLabel, monitorLabel;
    juce::ComboBox presetBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, saveBtn { "Save" };
    Knob *kMaster = nullptr, *kKeep = nullptr, *kInGain = nullptr, *kInAmt = nullptr, *kInRate = nullptr, *kGVol = nullptr;
    Combo *cBars = nullptr, *cQuant = nullptr, *cAfter = nullptr, *cMode = nullptr, *cInFx = nullptr, *cGuide = nullptr, *cPattern = nullptr;
    tideui::TriggerButton *undoB = nullptr, *redoB = nullptr, *stopAllB = nullptr, *playAllB = nullptr, *clearAllB = nullptr;
    juce::Label savedNote;
    juce::TooltipWindow tooltipWindow { this };
    juce::StringArray userPresets;
    float outShown = 0.f;
    juce::Rectangle<int> loopBox, inputBox, guideBox, masterBox, meterBox, clockBox;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TideLooperEditor)
};
