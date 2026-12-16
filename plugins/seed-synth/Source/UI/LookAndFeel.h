#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../Engine/Genome.h"

namespace seed::ui
{
namespace Colours
{
const juce::Colour bg { 0xff0d1410 }, soil { 0xff16201a }, panel { 0xff151e19 }, panelEdge { 0xff2a3a30 },
    leaf { 0xff8fd18a }, leafDim { 0xff4f7a4c }, gold { 0xffe8c872 }, text { 0xffe6efe4 }, textDim { 0xff9fb3a2 },
    stem { 0xff5f8a52 };

inline juce::Colour group(Group g)
{
    static const juce::uint32 c[] = { 0xff8fd18a, 0xffe8c872, 0xff6fb7e0, 0xffe88f6f, 0xffb58fe8, 0xff6fe0c8 };
    return juce::Colour(c[(int) g]);
}

// A colour for a patch: hue follows the waveform and FM, brightness the filter.
inline juce::Colour forGenome(const Genome& g)
{
    float hue = 0.36f - 0.3f * g[Osc1Wave] + 0.25f * g[FmAmount] + 0.1f * g[NoiseLevel];
    hue = hue - std::floor(hue);
    const float sat = 0.35f + 0.45f * g[Resonance] + 0.2f * g[Fold];
    const float bri = 0.45f + 0.5f * g[Cutoff];
    return juce::Colour::fromHSV(hue, juce::jlimit(0.0f, 1.0f, sat), juce::jlimit(0.0f, 1.0f, bri), 1.0f);
}
} // namespace Colours

class SeedLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SeedLookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText(juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::Font(juce::FontOptions(13.0f)); }
    juce::Font getTextButtonFont(juce::TextButton&, int h) override { return juce::Font(juce::FontOptions(juce::jmin(13.0f, h * 0.55f))); }
    juce::Label* createSliderTextBox(juce::Slider&) override;
};
} // namespace seed::ui
