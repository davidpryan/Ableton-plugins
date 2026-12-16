#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include "Params.h"
#include "LookAndFeel.h"

namespace mist::ui
{
using APVTS = juce::AudioProcessorValueTreeState;

/** Rotary slider with Ctrl/Cmd-drag fine adjustment. */
class KnobSlider : public juce::Slider
{
public:
    KnobSlider() { setVelocityModeParameters (1.0, 1, 0.0, false); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        const bool fine = e.mods.isCtrlDown() || e.mods.isCommandDown();
        setMouseDragSensitivity (fine ? 1800 : 220);
        juce::Slider::mouseDown (e);
    }
};

/** Labelled rotary knob attached to a parameter, with optional morph-modulation arc. */
class Knob : public juce::Component, public juce::SettableTooltipClient
{
public:
    Knob (APVTS& apvts, const juce::String& id, const juce::String& label, const juce::String& help) : name (label)
    {
        slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        slider.setTooltip (label + ": " + help);
        setTooltip (label + ": " + help);
        addAndMakeVisible (slider);
        attachment = std::make_unique<APVTS::SliderAttachment> (apvts, id, slider);
        if (auto* p = apvts.getParameter (id))
            slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 60, 14);
    }

    /** norm < 0 removes the modulation arc. */
    void setMod (float norm)
    {
        if (std::abs (norm - lastMod) < 1.0e-4f) return;
        lastMod = norm;
        slider.getProperties().set ("mod", (double) norm);
        slider.repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.setColour (col::textDim);
        g.setFont (juce::Font (juce::FontOptions ((float) getHeight() * 0.13f, juce::Font::bold)));
        g.drawText (name.toUpperCase(), 0, 0, getWidth(), (int) ((float) getHeight() * 0.16f), juce::Justification::centred);
    }
    void resized() override
    {
        const int top = (int) ((float) getHeight() * 0.16f);
        slider.setTextBoxStyle (juce::Slider::TextBoxBelow, false, getWidth(), juce::jmax (10, (int) ((float) getHeight() * 0.18f)));
        slider.setBounds (0, top, getWidth(), getHeight() - top);
    }

    juce::String name;
    KnobSlider slider;
    float lastMod = -2.0f;
    std::unique_ptr<APVTS::SliderAttachment> attachment;
};

class Combo : public juce::Component, public juce::SettableTooltipClient
{
public:
    Combo (APVTS& apvts, const juce::String& id, const juce::String& label, const juce::String& help) : name (label)
    {
        if (auto* p = apvts.getParameter (id)) box.addItemList (p->getAllValueStrings(), 1);
        box.setTooltip (label + ": " + help);
        setTooltip (label + ": " + help);
        addAndMakeVisible (box);
        attachment = std::make_unique<APVTS::ComboBoxAttachment> (apvts, id, box);
    }
    void paint (juce::Graphics& g) override
    {
        g.setColour (col::textDim);
        g.setFont (juce::Font (juce::FontOptions (juce::jmin (11.0f, (float) getHeight() * 0.2f), juce::Font::bold)));
        g.drawText (name.toUpperCase(), 0, getHeight() / 2 - (int) ((float) getHeight() * 0.32f), getWidth(), (int) ((float) getHeight() * 0.22f),
                    juce::Justification::centred);
    }
    void resized() override
    {
        const int bh = juce::jlimit (16, 34, (int) ((float) getHeight() * 0.36f));
        box.setBounds (4, getHeight() / 2 - (int) ((float) getHeight() * 0.08f), getWidth() - 8, bh);
    }
    juce::String name;
    juce::ComboBox box;
    std::unique_ptr<APVTS::ComboBoxAttachment> attachment;
};

class Toggle : public juce::Component, public juce::SettableTooltipClient
{
public:
    Toggle (APVTS& apvts, const juce::String& id, const juce::String& label, const juce::String& help, bool big = false) : isBig (big)
    {
        button.setButtonText (label);
        if (big) button.getProperties().set ("style", "freeze");
        button.setTooltip (label + ": " + help);
        setTooltip (label + ": " + help);
        addAndMakeVisible (button);
        attachment = std::make_unique<APVTS::ButtonAttachment> (apvts, id, button);
    }
    void resized() override
    {
        if (isBig) button.setBounds (getLocalBounds().reduced (2));
        else       button.setBounds (getLocalBounds().withSizeKeepingCentre (getWidth() - 4, juce::jmin (getHeight(), 26)));
    }
    bool isBig;
    juce::ToggleButton button;
    std::unique_ptr<APVTS::ButtonAttachment> attachment;
};

/** A titled grid of controls. Items are placed by (column, row, column span). */
class Panel : public juce::Component
{
public:
    Panel (const juce::String& t, juce::Colour c, int numCols, int numRows) : title (t), colour (c), cols (numCols), rows (numRows)
    {
        setInterceptsMouseClicks (false, true);
    }
    void add (juce::Component* comp, int col, int row, int colSpan = 1)
    {
        items.push_back ({ comp, col, row, colSpan });
        addAndMakeVisible (comp);
    }
    int weight() const { return cols; }

    void paint (juce::Graphics& g) override
    {
        const float s = (float) getHeight() / 132.0f;
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        g.setColour (col::panel);
        g.fillRoundedRectangle (r, 9.0f);
        g.setColour (col::panelEdge);
        g.drawRoundedRectangle (r, 9.0f, 1.0f);
        g.setColour (colour);
        g.fillRoundedRectangle (10.0f, 8.0f, 3.5f, 11.0f, 1.5f);
        g.setFont (juce::Font (juce::FontOptions (juce::jlimit (10.0f, 14.0f, 12.0f + s * 0.5f), juce::Font::bold)));
        g.drawText (title.toUpperCase(), 20, 3, getWidth() - 30, 20, juce::Justification::centredLeft);
    }
    void resized() override
    {
        const int top = 24, bottom = 4, side = 6;
        const float cw = (float) (getWidth() - 2 * side) / (float) cols;
        const float ch = (float) (getHeight() - top - bottom) / (float) rows;
        const float ih = juce::jmin (ch, 104.0f);          // cap the height so single-row pages do not get stretched
        for (auto& i : items)
            i.comp->setBounds (juce::Rectangle<float> ((float) side + cw * (float) i.col, (float) top + ch * (float) i.row + (ch - ih) * 0.5f,
                                                       cw * (float) i.span, ih).reduced (1.5f, 0.0f).toNearestInt());
    }
private:
    struct Item { juce::Component* comp; int col, row, span; };
    juce::String title;
    juce::Colour colour;
    int cols, rows;
    std::vector<Item> items;
};

/** XY morph pad bound to macroX / macroY. */
class MorphPad : public juce::Component, public juce::SettableTooltipClient
{
public:
    MorphPad (APVTS& apvts)
        : px (*apvts.getParameter (ids::macroX), [this] (float) { repaint(); }, apvts.undoManager),
          py (*apvts.getParameter (ids::macroY), [this] (float) { repaint(); }, apvts.undoManager),
          morphParam (apvts.getParameter (ids::morphOn)), xParam (apvts.getParameter (ids::macroX)), yParam (apvts.getParameter (ids::macroY))
    {
        setTooltip ("Morph pad: drag the dot to blend the four stored snapshots A to D. Turn Morph On to hear it. Double-click to centre.");
        px.sendInitialUpdate(); py.sendInitialUpdate();
    }

    void paint (juce::Graphics& g) override
    {
        auto r = getLocalBounds().toFloat();
        const bool on = morphParam != nullptr && morphParam->getValue() > 0.5f;
        const juce::Colour c = on ? col::morph : col::textDim;
        g.setColour (col::bg0);
        g.fillRoundedRectangle (r, 8.0f);
        juce::ColourGradient gr (c.withAlpha (on ? 0.14f : 0.05f), r.getCentreX(), r.getCentreY(), col::bg0, r.getX(), r.getY(), true);
        g.setGradientFill (gr);
        g.fillRoundedRectangle (r, 8.0f);
        g.setColour (col::panelEdge);
        g.drawRoundedRectangle (r.reduced (0.5f), 8.0f, 1.0f);
        g.setColour (col::panelEdge.withAlpha (0.55f));
        for (int k = 1; k < 4; ++k)
        {
            g.drawVerticalLine ((int) (r.getX() + r.getWidth() * (float) k / 4.0f), r.getY() + 4.0f, r.getBottom() - 4.0f);
            g.drawHorizontalLine ((int) (r.getY() + r.getHeight() * (float) k / 4.0f), r.getX() + 4.0f, r.getRight() - 4.0f);
        }
        g.setColour (c.withAlpha (0.8f));
        g.setFont (juce::Font (juce::FontOptions (15.0f, juce::Font::bold)));
        g.drawText ("A", getLocalBounds().reduced (8).removeFromTop (20).removeFromLeft (20), juce::Justification::centred);
        g.drawText ("B", getLocalBounds().reduced (8).removeFromTop (20).removeFromRight (20), juce::Justification::centred);
        g.drawText ("C", getLocalBounds().reduced (8).removeFromBottom (20).removeFromLeft (20), juce::Justification::centred);
        g.drawText ("D", getLocalBounds().reduced (8).removeFromBottom (20).removeFromRight (20), juce::Justification::centred);

        const auto pt = dotPos();
        g.setColour (c.withAlpha (0.35f));
        g.drawLine (r.getX(), pt.y, r.getRight(), pt.y, 1.0f);
        g.drawLine (pt.x, r.getY(), pt.x, r.getBottom(), 1.0f);
        for (int k = 3; k >= 1; --k)
        {
            g.setColour (c.withAlpha (0.08f * (float) (4 - k)));
            g.fillEllipse (pt.x - 7.0f - (float) k * 4.0f, pt.y - 7.0f - (float) k * 4.0f, 14.0f + (float) k * 8.0f, 14.0f + (float) k * 8.0f);
        }
        g.setColour (c.brighter (0.3f));
        g.fillEllipse (pt.x - 7.0f, pt.y - 7.0f, 14.0f, 14.0f);
        g.setColour (juce::Colours::white.withAlpha (0.9f));
        g.drawEllipse (pt.x - 7.0f, pt.y - 7.0f, 14.0f, 14.0f, 1.2f);
        if (! on)
        {
            g.setColour (col::textDim);
            g.setFont (juce::Font (juce::FontOptions (11.0f)));
            g.drawText ("Morph is off", getLocalBounds().withTrimmedBottom (6), juce::Justification::centredBottom);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override { px.beginGesture(); py.beginGesture(); move (e); }
    void mouseDrag (const juce::MouseEvent& e) override { move (e); }
    void mouseUp (const juce::MouseEvent&) override { px.endGesture(); py.endGesture(); }
    void mouseDoubleClick (const juce::MouseEvent&) override
    {
        px.setValueAsCompleteGesture (0.5f); py.setValueAsCompleteGesture (0.5f);
    }

private:
    juce::Point<float> dotPos() const
    {
        const float x = juce::jlimit (0.0f, 1.0f, xParam->getValue());
        const float y = juce::jlimit (0.0f, 1.0f, yParam->getValue());
        auto r = getLocalBounds().toFloat().reduced (10.0f);
        return { r.getX() + x * r.getWidth(), r.getBottom() - y * r.getHeight() };
    }
    void move (const juce::MouseEvent& e)
    {
        auto r = getLocalBounds().toFloat().reduced (10.0f);
        const float x = juce::jlimit (0.0f, 1.0f, (e.position.x - r.getX()) / r.getWidth());
        const float y = juce::jlimit (0.0f, 1.0f, (r.getBottom() - e.position.y) / r.getHeight());
        px.setValueAsPartOfGesture (xParam->convertFrom0to1 (x));
        py.setValueAsPartOfGesture (yParam->convertFrom0to1 (y));
    }
    juce::ParameterAttachment px, py;
    juce::RangedAudioParameter *morphParam, *xParam, *yParam;
};
}
