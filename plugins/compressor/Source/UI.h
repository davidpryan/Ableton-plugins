#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "ParamLayout.h"

namespace cmp::ui
{
using juce::Colour;
inline const Colour bg       { 0xff12141a };
inline const Colour panel    { 0xff1a1d25 };
inline const Colour panel2   { 0xff222631 };
inline const Colour edge     { 0xff2e3342 };
inline const Colour text     { 0xffdde2ee };
inline const Colour dim      { 0xff8b92a5 };
inline const Colour compCol  { 0xffff8a4c };
inline const Colour mbCol    { 0xff3ed49b };
inline const Colour tsCol    { 0xff56a9ff };
inline const Colour ckCol    { 0xffff5d8a };
inline const Colour masterCol{ 0xffb9a3ff };
inline const Colour grCol    { 0xffff4d4d };

class LnF : public juce::LookAndFeel_V4
{
public:
    LnF()
    {
        setColour (juce::ResizableWindow::backgroundColourId, bg);
        setColour (juce::Label::textColourId, text);
        setColour (juce::ComboBox::backgroundColourId, panel2);
        setColour (juce::ComboBox::textColourId, text);
        setColour (juce::ComboBox::outlineColourId, edge);
        setColour (juce::ComboBox::arrowColourId, dim);
        setColour (juce::PopupMenu::backgroundColourId, panel);
        setColour (juce::PopupMenu::textColourId, text);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, compCol.withAlpha (0.35f));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        setColour (juce::TextButton::buttonColourId, panel2);
        setColour (juce::TextButton::textColourOffId, text);
        setColour (juce::TextButton::textColourOnId, text);
        setColour (juce::Slider::textBoxTextColourId, text);
        setColour (juce::Slider::textBoxOutlineColourId, edge);
        setColour (juce::Slider::textBoxBackgroundColourId, bg);
        setColour (juce::Slider::textBoxHighlightColourId, compCol.withAlpha (0.4f));
        setColour (juce::TooltipWindow::backgroundColourId, panel2);
        setColour (juce::TooltipWindow::textColourId, text);
        setColour (juce::TooltipWindow::outlineColourId, edge);
        setColour (juce::AlertWindow::backgroundColourId, panel);
        setColour (juce::AlertWindow::textColourId, text);
        setColour (juce::TextEditor::backgroundColourId, bg);
        setColour (juce::TextEditor::textColourId, text);
    }

    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider& s) override
    {
        const auto accent = s.findColour (juce::Slider::rotarySliderFillColourId);
        auto area = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
        const float d = std::min (area.getWidth(), area.getHeight());
        auto r = juce::Rectangle<float> (d, d).withCentre (area.getCentre());
        const float cx = r.getCentreX(), cy = r.getCentreY(), rad = d * 0.5f;
        juce::Path track; track.addCentredArc (cx, cy, rad - 2.f, rad - 2.f, 0.f, a0, a1, true);
        g.setColour (edge); g.strokePath (track, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float ang = a0 + pos * (a1 - a0);
        const bool bipolar = s.getMinimum() < 0 && s.getMaximum() > 0 && std::abs (s.getMinimum() + s.getMaximum()) < 1e-6;
        const float from = bipolar ? a0 + 0.5f * (a1 - a0) : a0;
        juce::Path val; val.addCentredArc (cx, cy, rad - 2.f, rad - 2.f, 0.f, std::min (from, ang), std::max (from, ang), true);
        g.setColour (s.isEnabled() ? accent : dim);
        g.strokePath (val, juce::PathStrokeType (3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        auto body = r.reduced (7.f);
        g.setGradientFill (juce::ColourGradient (panel2.brighter (0.15f), body.getX(), body.getY(), panel.darker (0.3f), body.getRight(), body.getBottom(), false));
        g.fillEllipse (body);
        g.setColour (edge); g.drawEllipse (body, 1.f);
        juce::Path tick; tick.addRoundedRectangle (-1.5f, -body.getHeight() * 0.5f + 3.f, 3.f, body.getHeight() * 0.28f, 1.5f);
        g.setColour (text);
        g.fillPath (tick, juce::AffineTransform::rotation (ang).translated (cx, cy));
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hover, bool) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.f);
        const auto accent = b.findColour (juce::ToggleButton::tickColourId);
        const bool on = b.getToggleState();
        g.setColour (on ? accent.withAlpha (0.9f) : panel2);
        g.fillRoundedRectangle (r, 5.f);
        g.setColour (on ? accent.brighter (0.3f) : (hover ? dim : edge));
        g.drawRoundedRectangle (r, 5.f, 1.f);
        g.setColour (on ? juce::Colours::black.withAlpha (0.85f) : text);
        g.setFont (juce::FontOptions (12.5f, juce::Font::bold));
        g.drawFittedText (b.getButtonText(), b.getLocalBounds().reduced (3, 0), juce::Justification::centred, 1);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool hover, bool down) override
    {
        auto r = b.getLocalBounds().toFloat().reduced (1.f);
        g.setColour (down ? edge : (hover ? panel2.brighter (0.12f) : panel2));
        g.fillRoundedRectangle (r, 5.f);
        g.setColour (edge); g.drawRoundedRectangle (r, 5.f, 1.f);
    }

    void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
    {
        auto r = juce::Rectangle<float> (0.f, 0.f, (float) w, (float) h).reduced (0.5f);
        g.setColour (panel2); g.fillRoundedRectangle (r, 5.f);
        g.setColour (box.hasKeyboardFocus (false) ? dim : edge); g.drawRoundedRectangle (r, 5.f, 1.f);
        juce::Path p; const float cx = (float) w - 13.f, cy = (float) h * 0.5f;
        p.addTriangle (cx - 4.f, cy - 2.f, cx + 4.f, cy - 2.f, cx, cy + 3.f);
        g.setColour (dim); g.fillPath (p);
    }
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (13.f); }
    void positionComboBoxText (juce::ComboBox& box, juce::Label& l) override { l.setBounds (6, 1, box.getWidth() - 24, box.getHeight() - 2); l.setFont (juce::FontOptions (13.f)); }
    juce::Font getPopupMenuFont() override { return juce::FontOptions (13.5f); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::FontOptions (13.f); }
};

inline juce::String helpFor (int idx) { return getParamHelp (idx); }

class Knob : public juce::Component
{
public:
    Knob (juce::AudioProcessorValueTreeState& s, int index, const juce::String& label, Colour accent, bool large = false)
        : apvts (s), idx (index), big (large)
    {
        title.setText (label, juce::dontSendNotification);
        title.setJustificationType (juce::Justification::centred);
        title.setFont (juce::FontOptions (12.f, juce::Font::bold));
        title.setColour (juce::Label::textColourId, dim);
        title.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (title);
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 78, 17);
        slider.setColour (juce::Slider::rotarySliderFillColourId, accent);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        slider.setVelocityBasedMode (false);
        slider.setMouseDragSensitivity (180);
        addAndMakeVisible (slider);
        bind (index);
    }
    void bind (int index)
    {
        att.reset();
        idx = index;
        slider.textFromValueFunction = [this] (double v) { return formatValue (idx, (float) v); };
        slider.valueFromTextFunction = [this] (const juce::String& t)
        {
            auto* p = apvts.getParameter (kParamDefs[idx].id);
            return (double) p->convertFrom0to1 (p->getValueForText (t));
        };
        att = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, kParamDefs[idx].id, slider);
        slider.setDoubleClickReturnValue (true, kParamDefs[idx].def);
        slider.setTooltip (helpFor (idx));
        slider.updateText();
    }
    void resized() override
    {
        auto r = getLocalBounds();
        title.setBounds (r.removeFromTop (16));
        slider.setBounds (r);
    }
    juce::AudioProcessorValueTreeState& apvts;
    int idx; bool big;
    juce::Label title;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
};

class Toggle : public juce::ToggleButton
{
public:
    Toggle (juce::AudioProcessorValueTreeState& s, int idx, const juce::String& label, Colour accent)
    {
        setButtonText (label);
        setColour (juce::ToggleButton::tickColourId, accent);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, kParamDefs[idx].id, *this);
        setTooltip (helpFor (idx));
    }
    void bind (juce::AudioProcessorValueTreeState& s, int idx) { att.reset(); att = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (s, kParamDefs[idx].id, *this); setTooltip (helpFor (idx)); }
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
};

class Choice : public juce::ComboBox
{
public:
    Choice (juce::AudioProcessorValueTreeState& s, int idx)
    {
        int id = 1;
        for (auto& c : splitChoices (kParamDefs[idx].choices)) addItem (c, id++);
        att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, kParamDefs[idx].id, *this);
        setTooltip (helpFor (idx));
    }
    void bind (juce::AudioProcessorValueTreeState& s, int idx) { att.reset(); att = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (s, kParamDefs[idx].id, *this); setTooltip (helpFor (idx)); }
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
};

/** Stereo peak meter with hold. */
class LevelMeter : public juce::Component
{
public:
    void push (float l, float r)
    {
        const float d[2] = { l, r };
        for (int c = 0; c < 2; ++c)
        {
            const float db = juce::Decibels::gainToDecibels (d[c], -90.f);
            level[c] = db > level[c] ? db : level[c] - 1.6f;
            if (db >= hold[c]) { hold[c] = db; holdAge[c] = 0; } else if (++holdAge[c] > 45) hold[c] -= 1.2f;
            if (db > 0.f) clip[c] = true;
        }
        repaint();
    }
    void mouseDown (const juce::MouseEvent&) override { clip[0] = clip[1] = false; hold[0] = hold[1] = -90.f; }
    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        g.setColour (panel); g.fillRoundedRectangle (r, 4.f);
        auto bars = r.reduced (4.f, 18.f);
        const float bw = (bars.getWidth() - 3.f) / 2.f;
        auto yFor = [&] (float db) { return bars.getBottom() - bars.getHeight() * juce::jlimit (0.f, 1.f, (db + 60.f) / 60.f); };
        for (int c = 0; c < 2; ++c)
        {
            auto b = juce::Rectangle<float> (bars.getX() + c * (bw + 3.f), bars.getY(), bw, bars.getHeight());
            g.setColour (bg); g.fillRect (b);
            const float y = yFor (level[c]);
            juce::ColourGradient grad (juce::Colour (0xffff4d4d), 0.f, bars.getY(), juce::Colour (0xff3ed49b), 0.f, bars.getBottom(), false);
            grad.addColour (0.18, juce::Colour (0xfff2d03c));
            g.setGradientFill (grad);
            g.fillRect (b.withTop (y));
            g.setColour (text); g.fillRect (b.getX(), yFor (hold[c]), bw, 1.5f);
            g.setColour (clip[c] ? grCol : edge); g.fillRect (b.getX(), r.getY() + 5.f, bw, 5.f);
        }
        g.setColour (dim); g.setFont (10.f);
        g.drawText (label, getLocalBounds().removeFromBottom (16), juce::Justification::centred);
        g.setFont (9.f);
        for (int db : { -6, -12, -24, -48 })
            g.drawText (juce::String (db), (int) bars.getX() - 3, (int) yFor ((float) db) - 5, (int) bars.getWidth() + 6, 10, juce::Justification::centred);
    }
    juce::String label;
private:
    float level[2] { -90.f, -90.f }, hold[2] { -90.f, -90.f }; int holdAge[2] {}; bool clip[2] {};
};
} // namespace cmp::ui
