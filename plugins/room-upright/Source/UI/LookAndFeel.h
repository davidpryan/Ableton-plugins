#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace ru::ui
{
namespace Colours
{
const juce::Colour bg { 0xff1b1512 }, panel { 0xff271f1a }, panelEdge { 0xff3a2e26 }, wood { 0xff4a3426 },
    accent { 0xffe0a458 }, accentDim { 0xff8a6436 }, text { 0xfff1e6d2 }, textDim { 0xffb3a48f }, ivory { 0xfff4ecdc };
}

class RoomLookAndFeel : public juce::LookAndFeel_V4
{
public:
    RoomLookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::Font(juce::FontOptions(13.0f)); }
    juce::Font getTextButtonFont(juce::TextButton&, int h) override { return juce::Font(juce::FontOptions(juce::jmin(13.0f, h * 0.55f))); }
    juce::Label* createSliderTextBox(juce::Slider&) override;
};
} // namespace ru::ui
