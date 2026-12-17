// Drift Generator UI kit: look-and-feel, vector-drawn knobs and small reusable widgets. No image assets.
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <memory>
#include <vector>
#include "Theme.h"

namespace dgui {

//==============================================================================
class DgLookAndFeel : public juce::LookAndFeel_V4
{
public:
    DgLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float sliderPos, float minPos,
                           float maxPos, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return uiFont (13.f, true); }
    juce::Font getPopupMenuFont() override { return uiFont (14.f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return uiFont (13.f, true); }
    void drawTooltip (juce::Graphics&, const juce::String&, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int> screenPos, juce::Rectangle<int> parentArea) override;
};

//==============================================================================
// Rounded panel with a title; children are laid out by `layout` in the content area.
class Section : public juce::Component
{
public:
    Section (const juce::String& t, juce::Colour accentColour = pal::amber) : title (t), accent (accentColour) {}
    void paint (juce::Graphics&) override;
    void resized() override { if (layout) layout (getContentArea()); }
    juce::Rectangle<int> getContentArea() const { return getLocalBounds().withTrimmedTop (22).reduced (8, 2).withTrimmedBottom (4); }
    std::function<void (juce::Rectangle<int>)> layout;
    juce::String title;
    juce::Colour accent;
};

// Small dim caption text (non-interactive).
class Caption : public juce::Component
{
public:
    explicit Caption (const juce::String& t) : text (t) { setInterceptsMouseClicks (false, false); }
    void paint (juce::Graphics&) override;
    juce::String text;
};

//==============================================================================
// Rotary knob + caption + value read-out. Bound to a parameter, or free-standing (no parameter).
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& caption,
          std::function<juce::String (double)> formatter = {}, juce::Colour accent = pal::amber);
    // Free-standing knob (not a parameter).
    Knob (const juce::String& caption, double minV, double maxV, double defaultV,
          std::function<juce::String (double)> formatter = {}, juce::Colour accent = pal::amber);
    void setHelp (const juce::String& name, const juce::String& text);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
    juce::String caption;
    std::function<juce::String (double)> format;
private:
    void init (juce::Colour accent);
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

//==============================================================================
// Row/grid of mutually exclusive buttons bound to a choice or integer parameter.
class ChoiceButtons : public juce::Component, public juce::SettableTooltipClient
{
public:
    // intValues: real parameter values per option (for non-choice params; when empty, value = range start + index).
    ChoiceButtons (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::StringArray labels,
                   int columns, std::vector<int> intValues = {}, juce::Colour accent = pal::amber);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    int getSelected() const { return selected; }
private:
    int indexAt (juce::Point<int>) const;
    juce::Rectangle<float> cellBounds (int i) const;
    float realValueFor (int i) const;
    void select (int i);
    juce::StringArray names;
    std::vector<int> values;
    int cols, selected = 0, hover = -1;
    bool isChoice = false;
    juce::Colour accent;
    juce::RangedAudioParameter* param = nullptr;
    std::unique_ptr<juce::ParameterAttachment> attachment;
};

//==============================================================================
// Single-line combo bound to a choice parameter.
class ChoiceCombo : public juce::ComboBox
{
public:
    ChoiceCombo (juce::AudioProcessorValueTreeState&, const juce::String& paramId);
private:
    std::unique_ptr<juce::ComboBoxParameterAttachment> attachment;
};

// Toggle bound to a bool parameter.
class ParamToggle : public juce::ToggleButton
{
public:
    ParamToggle (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& label,
                 juce::Colour accent = pal::amber);
private:
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

// Small die button used to re-seed the random generator.
class DiceButton : public juce::Button
{
public:
    explicit DiceButton (const juce::String& label = "RESEED") : juce::Button ("Reseed"), text (label) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
private:
    juce::String text;
};

// Bottom status bar showing the explanation of the hovered control.
class HelpBar : public juce::Component
{
public:
    void setHelp (const juce::String& name, const juce::String& body) { title = name; text = body; repaint(); }
    void paint (juce::Graphics&) override;
private:
    juce::String title, text;
};

juce::RangedAudioParameter* findParam (juce::AudioProcessorValueTreeState&, const juce::String& id);

} // namespace dgui
