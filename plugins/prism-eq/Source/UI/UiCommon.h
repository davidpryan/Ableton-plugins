#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "../DSP/BandDesign.h"

namespace ui
{
namespace col
{
const juce::Colour bg (0xff101218), panel (0xff181b23), panel2 (0xff20242f), line (0xff2c3140), text (0xffe6e9f1), dim (0xff8b92a5),
                   accent (0xff6ee7c8), accent2 (0xffffb454), warn (0xffff6b6b), blue (0xff6aa9ff);
}
inline juce::Colour bandColour (int i)
{
    static const juce::uint32 c[] = { 0xffff6b6b, 0xffffa65c, 0xffffd95c, 0xffa8e063, 0xff4fe0a0, 0xff4fd8e0, 0xff5cb2ff, 0xff7c8cff,
                                      0xffb07cff, 0xffe07cff, 0xffff7cc4, 0xffff8a8a };
    return juce::Colour (c[i % 12]).withMultipliedBrightness (i >= 12 ? 0.8f : 1.f);
}

inline juce::String freqText (double f)
{
    if (f >= 1000.0) return juce::String (f / 1000.0, f >= 10000.0 ? 1 : 2) + " kHz";
    return juce::String (f, f >= 100.0 ? 0 : 1) + " Hz";
}
inline juce::String freqShort (double f) { return f >= 1000.0 ? juce::String (f / 1000.0, 1) + "k" : juce::String (juce::roundToInt (f)); }
inline juce::String noteName (double f)
{
    if (f < 8.0) return {};
    const double m = 69.0 + 12.0 * std::log2 (f / 440.0);
    const int n = (int) std::lround (m);
    static const char* nm[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const int cents = (int) std::lround ((m - n) * 100.0);
    return juce::String (nm[((n % 12) + 12) % 12]) + juce::String (n / 12 - 1) + (cents ? (cents > 0 ? " +" : " ") + juce::String (cents) + "c" : juce::String());
}

class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel()
    {
        setColour (juce::ComboBox::backgroundColourId, col::panel2);
        setColour (juce::ComboBox::textColourId, col::text);
        setColour (juce::ComboBox::outlineColourId, col::line);
        setColour (juce::PopupMenu::backgroundColourId, col::panel2);
        setColour (juce::PopupMenu::textColourId, col::text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, col::accent.withAlpha (0.3f));
        setColour (juce::PopupMenu::highlightedTextColourId, col::text);
        setColour (juce::TextButton::buttonColourId, col::panel2);
        setColour (juce::TextButton::textColourOffId, col::text);
        setColour (juce::TextButton::textColourOnId, col::bg);
        setColour (juce::Label::textColourId, col::text);
        setColour (juce::TextEditor::backgroundColourId, col::bg);
        setColour (juce::TextEditor::textColourId, col::text);
        setColour (juce::TextEditor::outlineColourId, col::line);
        setColour (juce::TooltipWindow::backgroundColourId, col::panel2);
        setColour (juce::TooltipWindow::textColourId, col::text);
        setColour (juce::Slider::textBoxTextColourId, col::text);
        setColour (juce::Slider::textBoxBackgroundColourId, col::bg);
        setColour (juce::Slider::backgroundColourId, col::line);
        setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
        const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f, cx = b.getCentreX(), cy = b.getCentreY();
        const float ang = a0 + pos * (a1 - a0), th = juce::jmax (2.5f, r * 0.14f);
        const juce::Colour c = s.findColour (juce::Slider::rotarySliderFillColourId);
        juce::Path track; track.addCentredArc (cx, cy, r - th, r - th, 0, a0, a1, true);
        g.setColour (juce::Colours::white.withAlpha (0.08f));
        g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0;
        const float zero = bipolar ? (float) s.valueToProportionOfLength (0.0) : 0.f;
        juce::Path val; val.addCentredArc (cx, cy, r - th, r - th, 0, a0 + zero * (a1 - a0), ang, true);
        g.setColour (s.isEnabled() ? c : c.withAlpha (0.3f));
        g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float ir = r - th * 2.0f;
        g.setGradientFill (juce::ColourGradient (juce::Colour (0xff343a4a), cx, cy - ir, juce::Colour (0xff171a22), cx, cy + ir, false));
        g.fillEllipse (cx - ir, cy - ir, ir * 2, ir * 2);
        juce::Path p; p.addRoundedRectangle (-1.5f, -ir, 3.f, ir * 0.5f, 1.4f);
        g.setColour (juce::Colours::white); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool over, bool) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.5f);
        const bool on = b.getToggleState();
        const juce::Colour c = b.findColour (juce::ToggleButton::tickColourId);
        g.setColour (on ? c.withAlpha (0.28f) : col::panel2.brighter (over ? 0.1f : 0.f));
        g.fillRoundedRectangle (r, 5.f);
        g.setColour (on ? c : col::line);
        g.drawRoundedRectangle (r, 5.f, 1.2f);
        g.setColour (on ? col::text : col::dim);
        g.setFont (juce::Font (juce::FontOptions (12.5f)));
        g.drawText (b.getButtonText(), r, juce::Justification::centred);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& c, bool over, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.f);
        const bool on = b.getToggleState();
        g.setColour (on ? col::accent : (down ? c.brighter (0.25f) : over ? c.brighter (0.12f) : c));
        g.fillRoundedRectangle (r, 5.f);
        g.setColour (col::line); g.drawRoundedRectangle (r, 5.f, 1.f);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c) override
    {
        auto r = juce::Rectangle<float> (0, 0, (float) w, (float) h).reduced (1.f);
        g.setColour (c.findColour (juce::ComboBox::backgroundColourId)); g.fillRoundedRectangle (r, 5.f);
        g.setColour (col::line); g.drawRoundedRectangle (r, 5.f, 1.f);
        juce::Path t; const float cx = (float) w - 11.f, cy = (float) h * 0.5f;
        t.addTriangle (cx - 3.5f, cy - 2.f, cx + 3.5f, cy - 2.f, cx, cy + 2.5f);
        g.setColour (col::accent); g.fillPath (t);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::Font (juce::FontOptions (12.5f)); }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { l.setBounds (6, 1, b.getWidth() - 22, b.getHeight() - 2); l.setFont (getComboBoxFont (b)); }
    juce::Font getPopupMenuFont() override { return juce::Font (juce::FontOptions (13.f)); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (12.5f)); }
    juce::Font getLabelFont (juce::Label&) override { return juce::Font (juce::FontOptions (12.f)); }
};

// Rotary knob with caption + value readout, bound to a parameter (re-bindable).
class ParamKnob : public juce::Component
{
public:
    ParamKnob (const juce::String& caption, juce::Colour c = col::accent) : title (caption)
    {
        slider.setSliderStyle (juce::Slider::RotaryVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 15);
        slider.setColour (juce::Slider::rotarySliderFillColourId, c);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        slider.setMouseDragSensitivity (180);
        slider.setScrollWheelEnabled (true);
        slider.setPopupDisplayEnabled (false, false, nullptr);
        addAndMakeVisible (slider);
    }
    void attach (juce::AudioProcessorValueTreeState& s, const juce::String& id)
    {
        att.reset();
        slider.setNumDecimalPlacesToDisplay (2);
        att = std::make_unique<juce::SliderParameterAttachment> (*s.getParameter (id), slider, s.undoManager);
        if (auto* p = s.getParameter (id))
        {
            slider.textFromValueFunction = [p] (double v) { return p->getText (p->convertTo0to1 ((float) v), 32); };
            slider.valueFromTextFunction = [p] (const juce::String& t) { return (double) p->convertFrom0to1 (p->getValueForText (t)); };
            slider.updateText();
        }
        slider.setDoubleClickReturnValue (true, s.getParameter (id)->convertFrom0to1 (s.getParameter (id)->getDefaultValue()));
    }
    void detach() { att.reset(); }
    void setEnabledLook (bool e) { slider.setEnabled (e); setAlpha (e ? 1.f : 0.45f); }
    void resized() override { auto r = getLocalBounds(); r.removeFromTop (14); slider.setBounds (r); }
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::dim); g.setFont (juce::Font (juce::FontOptions (11.5f)));
        g.drawText (title, getLocalBounds().removeFromTop (14), juce::Justification::centred);
    }
    juce::Slider slider;
    juce::String title;
private:
    std::unique_ptr<juce::SliderParameterAttachment> att;
};

class ParamCombo : public juce::ComboBox
{
public:
    void attach (juce::AudioProcessorValueTreeState& s, const juce::String& id)
    {
        att.reset();
        clear (juce::dontSendNotification);
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (s.getParameter (id)))
        {
            addItemList (p->choices, 1);
            att = std::make_unique<juce::ComboBoxParameterAttachment> (*p, *this, s.undoManager);
        }
    }
    void detach() { att.reset(); }
private:
    std::unique_ptr<juce::ComboBoxParameterAttachment> att;
};

class ParamToggle : public juce::ToggleButton
{
public:
    explicit ParamToggle (const juce::String& text, juce::Colour c = col::accent) { setButtonText (text); setColour (juce::ToggleButton::tickColourId, c); }
    void attach (juce::AudioProcessorValueTreeState& s, const juce::String& id)
    {
        att.reset();
        att = std::make_unique<juce::ButtonParameterAttachment> (*s.getParameter (id), *this, s.undoManager);
    }
    void detach() { att.reset(); }
private:
    std::unique_ptr<juce::ButtonParameterAttachment> att;
};
} // namespace ui
