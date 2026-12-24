#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ps::ui
{
namespace Colours
{
const juce::Colour bg { 0xff12161f }, panel { 0xff1a202b }, panelEdge { 0xff2c3445 }, wood { 0xff5a3c28 },
    accent { 0xffe9b44c }, accentDim { 0xff8a6a2c }, text { 0xffe9e4d8 }, textDim { 0xff98a0b0 }, ivory { 0xfff3ead6 },
    brass { 0xffd9b26a }, steel { 0xffc9d1dc }, glow { 0xffffd27a }, stringRed { 0xffc8483c }, stringBlue { 0xff3c6fc8 };
}

class StringsLookAndFeel : public juce::LookAndFeel_V4
{
public:
    StringsLookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::Font(juce::FontOptions(13.0f)); }
    juce::Font getTextButtonFont(juce::TextButton&, int h) override { return juce::Font(juce::FontOptions(juce::jmin(13.0f, h * 0.55f))); }
    juce::Label* createSliderTextBox(juce::Slider&) override;
};
} // namespace ps::ui
