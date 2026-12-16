#pragma once
#include "../Engine/Sample.h"
#include <juce_gui_basics/juce_gui_basics.h>

namespace sm::ui
{
namespace colours
{
const juce::Colour bg { 0xff101317 };
const juce::Colour panel { 0xff181c22 };
const juce::Colour panelHi { 0xff222833 };
const juce::Colour outline { 0xff2c323d };
const juce::Colour text { 0xffe8e6e3 };
const juce::Colour dim { 0xff8a919d };
const juce::Colour accent { 0xff4fd1c5 };
juce::Colour category(Category c);
juce::Colour pad(int p);
} // namespace colours

class SampleMapLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SampleMapLookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::Font(juce::FontOptions(13.0f)); }
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return juce::Font(juce::FontOptions(12.0f, juce::Font::bold)); }
    juce::Label* createSliderTextBox(juce::Slider&) override;
};
} // namespace sm::ui
