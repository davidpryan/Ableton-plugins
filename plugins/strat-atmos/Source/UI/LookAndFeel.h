#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace sa::ui
{
namespace colours
{
const juce::Colour bg { 0xff15120f };
const juce::Colour panel { 0xff201c18 };
const juce::Colour panelHi { 0xff2c2620 };
const juce::Colour outline { 0xff3d352c };
const juce::Colour text { 0xfff2e9da };
const juce::Colour dim { 0xff9c9283 };
const juce::Colour accent { 0xffe8b04a };
const juce::Colour pedal { 0xff7fd16b };
const juce::Colour amp { 0xffe8b04a };
const juce::Colour cab { 0xff4fc9c0 };
const juce::Colour fx { 0xff9d8cff };
const juce::Colour verb { 0xff6fb3ff };
// 1.1
const juce::Colour fuzz { 0xffff7a4d };
const juce::Colour od { 0xff7fd16b };
const juce::Colour stompChorus { 0xff58c7e8 };
const juce::Colour wall { 0xffff79c6 };
const juce::Colour stomp { 0xff191613 };
} // namespace colours

class StratLookAndFeel : public juce::LookAndFeel_V4
{
public:
    StratLookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::Font(juce::FontOptions(13.0f)); }
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return juce::Font(juce::FontOptions(12.0f, juce::Font::bold)); }
    juce::Label* createSliderTextBox(juce::Slider&) override;
    void drawLabel(juce::Graphics&, juce::Label&) override;
};
} // namespace sa::ui
