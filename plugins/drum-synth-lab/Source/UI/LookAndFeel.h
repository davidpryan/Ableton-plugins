#pragma once
#include <juce_gui_basics/juce_gui_basics.h>

namespace dsl::ui
{
namespace colours
{
const juce::Colour bg { 0xff121418 };
const juce::Colour panel { 0xff1b1e24 };
const juce::Colour panelHi { 0xff242832 };
const juce::Colour outline { 0xff2e333d };
const juce::Colour text { 0xffe9e6e1 };
const juce::Colour dim { 0xff8b919c };
const juce::Colour accent { 0xffff5a5f };
// one colour per slot
inline juce::Colour band(int b)
{
    static const juce::Colour c[8] = { juce::Colour(0xffff5a5f), juce::Colour(0xffffa94d), juce::Colour(0xffffd43b), juce::Colour(0xff69db7c),
                                       juce::Colour(0xff38d9a9), juce::Colour(0xff4dabf7), juce::Colour(0xff9775fa), juce::Colour(0xfff783ac) };
    return c[b & 7];
}
} // namespace colours

class LabLookAndFeel : public juce::LookAndFeel_V4
{
public:
    LabLookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::Font(juce::FontOptions(13.0f)); }
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return juce::Font(juce::FontOptions(12.0f, juce::Font::bold)); }
    juce::Label* createSliderTextBox(juce::Slider&) override;
    void drawLabel(juce::Graphics&, juce::Label&) override;
};
} // namespace dsl::ui
