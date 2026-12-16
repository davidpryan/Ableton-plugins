// Chord Engine UI kit: palette, look-and-feel, vector-drawn knobs and small reusable widgets.
// Everything is drawn in code (no image assets).
#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <functional>
#include <memory>
#include <vector>

namespace ceui {

namespace pal {
inline const juce::Colour bg      { 0xff0a0e13 };
inline const juce::Colour panel   { 0xff131922 };
inline const juce::Colour panelHi { 0xff1b2430 };
inline const juce::Colour line    { 0xff293445 };
inline const juce::Colour teal    { 0xff2ee6c8 };
inline const juce::Colour pink    { 0xffff4f9a };
inline const juce::Colour text    { 0xffe3ecf2 };
inline const juce::Colour dim     { 0xff7f8d9c };
inline const juce::Colour amber   { 0xfff5b942 };
inline const juce::Colour violet  { 0xff9b7bff };
}

inline juce::Font uiFont (float h, bool bold = false)
{
    return juce::Font (juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain));
}

//==============================================================================
class ChordLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ChordLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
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
    Section (const juce::String& t, juce::Colour accentColour = pal::teal) : title (t), accent (accentColour) {}
    void paint (juce::Graphics&) override;
    void resized() override { if (layout) layout (getContentArea()); }
    juce::Rectangle<int> getContentArea() const { return getLocalBounds().withTrimmedTop (20).reduced (8, 2).withTrimmedBottom (4); }
    std::function<void (juce::Rectangle<int>)> layout;
    juce::String title;
    juce::Colour accent;
};

//==============================================================================
// Rotary knob + caption + value read-out bound to a parameter.
class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramId, const juce::String& caption,
          std::function<juce::String (double)> formatter = {}, juce::Colour accent = pal::teal);
    void setHelp (const juce::String& name, const juce::String& text);
    void paint (juce::Graphics&) override;
    void resized() override;
    juce::Slider slider;
    juce::String caption;
    std::function<juce::String (double)> format;
private:
    std::unique_ptr<juce::SliderParameterAttachment> attachment;
};

//==============================================================================
// Row/grid of mutually exclusive buttons bound to a choice or integer parameter.
class ChoiceButtons : public juce::Component, public juce::SettableTooltipClient
{
public:
    // labels: caption per option. intValues: real parameter values per option (for non-choice params;
    // when empty, value = param range start + index). For AudioParameterChoice the index is used.
    ChoiceButtons (juce::AudioProcessorValueTreeState&, const juce::String& paramId, juce::StringArray labels,
                   int columns, std::vector<int> intValues = {}, juce::Colour accent = pal::teal);
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void focusGained (FocusChangeType) override { repaint(); }
    void focusLost (FocusChangeType) override { repaint(); }
    int getSelected() const { return selected; }
    // optional glyph drawn above the label (e.g. pattern icons)
    std::function<void (juce::Graphics&, juce::Rectangle<float>, int, bool)> iconPainter;
    float labelHeightRatio = 1.f;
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
                 juce::Colour accent = pal::teal);
private:
    std::unique_ptr<juce::ButtonParameterAttachment> attachment;
};

// Small die button used to re-seed the random generator.
class DiceButton : public juce::Button
{
public:
    DiceButton() : juce::Button ("Reseed") {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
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

} // namespace ceui
