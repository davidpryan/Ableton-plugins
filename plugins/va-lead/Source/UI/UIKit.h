#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "../PluginProcessor.h"

namespace vaui
{
namespace col
{
const juce::Colour bg(0xff12141a), panel(0xff1b1e27), panel2(0xff242936), edge(0xff2f3545), text(0xffe9ecf4),
                   dim(0xff8b93a7), accent(0xffff5fa2), accent2(0xff4fe0d0), accent3(0xffffc861), warn(0xffff7a59);
}

class VaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VaLookAndFeel();
    void drawRotarySlider(juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider(juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawComboBox(juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void drawToggleButton(juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&, bool highlighted, bool down) override;
    juce::Font getComboBoxFont(juce::ComboBox&) override { return juce::FontOptions(12.5f); }
    juce::Font getPopupMenuFont() override { return juce::FontOptions(13.5f); }
    juce::Font getTextButtonFont(juce::TextButton&, int) override { return juce::FontOptions(13.f, juce::Font::bold); }
};

// Rotary knob with name underneath; shows the value while hovered or dragged. Double-click resets.
class Knob : public juce::Component
{
public:
    Knob(VaLeadProcessor& p, const juce::String& paramId, const juce::String& label);
    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseEnter(const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit(const juce::MouseEvent&) override { hover = false; repaint(); }
    juce::Slider slider;
    void setAccent(juce::Colour c) { slider.setColour(juce::Slider::rotarySliderFillColourId, c); }
private:
    juce::String text;
    bool hover = false;
    std::unique_ptr<juce::SliderParameterAttachment> attach;
    int paramIndex = -1;
};

class AmountBar : public juce::Slider
{
public:
    AmountBar(VaLeadProcessor& p, const juce::String& paramId);
private:
    std::unique_ptr<juce::SliderParameterAttachment> attach;
};

class Combo : public juce::Component
{
public:
    Combo(VaLeadProcessor& p, const juce::String& paramId, const juce::String& label = {});
    void resized() override;
    void paint(juce::Graphics&) override;
    juce::ComboBox box;
private:
    juce::String text;
    std::unique_ptr<juce::ComboBoxParameterAttachment> attach;
};

class Led : public juce::Component
{
public:
    Led(VaLeadProcessor& p, const juce::String& paramId, const juce::String& label);
    void resized() override { button.setBounds(getLocalBounds()); }
    juce::ToggleButton button;
private:
    std::unique_ptr<juce::ButtonParameterAttachment> attach;
};

class Panel : public juce::Component
{
public:
    explicit Panel(juce::String t, juce::Colour c = col::accent) : title(std::move(t)), colour(c) {}
    void paint(juce::Graphics&) override;
    juce::Rectangle<int> content() const { return getLocalBounds().reduced(8, 6).withTrimmedTop(18); }
    juce::String title; juce::Colour colour;
};

// ---- live displays
class ScopeView : public juce::Component, private juce::Timer
{
public:
    explicit ScopeView(VaLeadProcessor& p) : proc(p) { startTimerHz(30); }
    void paint(juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    VaLeadProcessor& proc;
};

class FilterView : public juce::Component, private juce::Timer
{
public:
    FilterView(VaLeadProcessor& p) : proc(p) { startTimerHz(24); }
    void paint(juce::Graphics&) override;
private:
    void timerCallback() override;
    VaLeadProcessor& proc;
    float lastHash = -1.f;
};

class EnvView : public juce::Component, private juce::Timer
{
public:
    EnvView(VaLeadProcessor& p, int envIndex, juce::Colour c) : proc(p), env(envIndex), colour(c) { startTimerHz(20); }
    void paint(juce::Graphics&) override;
private:
    void timerCallback() override;
    VaLeadProcessor& proc; int env; juce::Colour colour; float lastHash = -1.f;
};

class LfoView : public juce::Component, private juce::Timer
{
public:
    LfoView(VaLeadProcessor& p, int lfoIndex) : proc(p), lfo(lfoIndex) { startTimerHz(20); }
    void paint(juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    VaLeadProcessor& proc; int lfo;
};

class MeterView : public juce::Component, private juce::Timer
{
public:
    explicit MeterView(VaLeadProcessor& p) : proc(p) { startTimerHz(30); }
    void paint(juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    VaLeadProcessor& proc; float shown = 0.f;
};

// 16-step pattern editor: on/off, transpose, velocity, gate lanes
class StepGrid : public juce::Component, private juce::Timer
{
public:
    explicit StepGrid(VaLeadProcessor& p) : proc(p) { startTimerHz(30); }
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
private:
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> laneArea(int lane) const;
    void edit(const juce::MouseEvent&, bool begin);
    VaLeadProcessor& proc;
    int dragLane = -1; int lastStep = -1; float toggleTarget = 1.f;
};
} // namespace vaui
