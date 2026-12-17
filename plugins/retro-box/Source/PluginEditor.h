#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <map>
#include <memory>
#include <vector>
#include "PluginProcessor.h"
#include "LookAndFeel.h"

namespace rb::ui
{
using TipMap = std::map<juce::Component*, juce::String>;
using SliderAttachment   = juce::AudioProcessorValueTreeState::SliderAttachment;
using ButtonAttachment   = juce::AudioProcessorValueTreeState::ButtonAttachment;
using ComboBoxAttachment = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

inline const rb::ParamDef& findDef(const juce::String& id)
{
    for (auto& d : rb::paramDefs())
        if (id == d.id) return d;
    jassertfalse;
    return rb::paramDefs().front();
}

inline juce::String formatParam(const rb::ParamDef& d, double v)
{
    const juce::String unit(d.unit);
    if (juce::String(d.id) == "noiseLevel" && v <= (double) d.min + 0.05) return "Off";
    if (juce::String(d.id) == "digRate" && v >= 48000.0 - 1.0) return "Off";
    if (juce::String(d.id) == "vinMonoBass" && v < 20.0) return "Off";
    if (juce::String(d.id) == "digRate" && v >= 10000.0) return juce::String(v / 1000.0, 1) + " kHz";

    int dec = 0;
    const float range = d.max - d.min;
    if (unit == "%") dec = 0;
    else if (unit == " dB") dec = 1;
    else if (range <= 5.0f) dec = 2;
    else if (range <= 20.0f) dec = 1;

    juce::String s(v, dec);
    if (d.min < 0.0f && d.max > 0.0f && unit.isEmpty() && v > 0.0) s = "+" + s;
    return s + unit;
}

//==============================================================================
// Rotary slider with shift-drag fine control.
class KnobSlider : public juce::Slider
{
public:
    KnobSlider()
    {
        setSliderStyle(juce::Slider::RotaryHorizontalVerticalDrag);
        setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
        setRotaryParameters(juce::MathConstants<float>::pi * 1.2f, juce::MathConstants<float>::pi * 2.8f, true);
        setMouseDragSensitivity(250);
    }
    void mouseDown(const juce::MouseEvent& e) override
    {
        setMouseDragSensitivity(e.mods.isShiftDown() ? 1800 : 250);
        juce::Slider::mouseDown(e);
    }
    void mouseDrag(const juce::MouseEvent& e) override
    {
        setMouseDragSensitivity(e.mods.isShiftDown() ? 1800 : 250);
        juce::Slider::mouseDrag(e);
    }
};

// Knob + name above + value text below, bound to one float parameter.
class ParamKnob : public juce::Component
{
public:
    ParamKnob(juce::AudioProcessorValueTreeState& apvts, const rb::ParamDef& d, juce::Colour colour, TipMap* tips)
        : def(d)
    {
        addAndMakeVisible(slider);
        slider.setColour(juce::Slider::rotarySliderFillColourId, colour);
        attachment = std::make_unique<SliderAttachment>(apvts, d.id, slider);
        slider.textFromValueFunction = [this](double v) { return formatParam(def, v); };
        slider.valueFromTextFunction = [](const juce::String& t)
        {
            double v = t.retainCharacters("0123456789.-+").getDoubleValue();
            if (t.containsIgnoreCase("k")) v *= 1000.0;
            return v;
        };
        slider.setDoubleClickReturnValue(true, (double) d.def);
        slider.setTooltip(d.tip);
        slider.onValueChange = [this] { repaint(); };
        if (tips != nullptr) (*tips)[&slider] = juce::String(d.name) + " - " + d.tip;
    }

    void paint(juce::Graphics& g) override
    {
        const float fh = fontHeight();
        g.setColour(col::textDim);
        g.setFont(makeFont(fh));
        g.drawText(def.name, 0, 0, getWidth(), (int) (fh * 1.35f), juce::Justification::centred, true);
        g.setColour(col::text);
        g.setFont(makeFont(fh, true));
        g.drawText(slider.getTextFromValue(slider.getValue()), 0, getHeight() - (int) (fh * 1.35f),
                   getWidth(), (int) (fh * 1.35f), juce::Justification::centred, true);
    }

    void resized() override
    {
        const int th = (int) (fontHeight() * 1.35f);
        slider.setBounds(0, th, getWidth(), juce::jmax(1, getHeight() - th * 2));
    }

    KnobSlider slider;
private:
    float fontHeight() const
    {
        return juce::jlimit(8.0f, 24.0f, juce::jmin((float) getWidth() * 0.15f, (float) getHeight() * 0.16f));
    }
    const rb::ParamDef& def;
    std::unique_ptr<SliderAttachment> attachment;
};

// Name above + combo box, bound to one choice parameter.
class ParamChoice : public juce::Component
{
public:
    ParamChoice(juce::AudioProcessorValueTreeState& apvts, const rb::ParamDef& d, TipMap* tips) : def(d)
    {
        juce::StringArray items;
        items.addTokens(d.choices, "|", "");
        box.addItemList(items, 1);
        addAndMakeVisible(box);
        attachment = std::make_unique<ComboBoxAttachment>(apvts, d.id, box);
        box.setTooltip(d.tip);
        if (tips != nullptr) (*tips)[&box] = juce::String(d.name) + " - " + d.tip;
    }
    void paint(juce::Graphics& g) override
    {
        g.setColour(col::textDim);
        g.setFont(makeFont(nameH() * 0.8f));
        g.drawText(def.name, 0, 0, getWidth(), (int) nameH(), juce::Justification::centredLeft, true);
    }
    void resized() override
    {
        const int n = (int) nameH();
        box.setBounds(0, n, getWidth(), juce::jmax(1, getHeight() - n));
    }
private:
    float nameH() const { return juce::jlimit(9.0f, 20.0f, (float) getHeight() * 0.36f); }
    const rb::ParamDef& def;
    juce::ComboBox box;
    std::unique_ptr<ComboBoxAttachment> attachment;
};

// Module power button bound to a bool parameter.
class ParamPower : public juce::ToggleButton
{
public:
    ParamPower(juce::AudioProcessorValueTreeState& apvts, const rb::ParamDef& d, juce::Colour colour, TipMap* tips)
    {
        getProperties().set("power", true);
        setColour(juce::ToggleButton::tickColourId, colour);
        setTooltip(d.tip);
        attachment = std::make_unique<ButtonAttachment>(apvts, d.id, *this);
        if (tips != nullptr) (*tips)[this] = juce::String(d.name) + " - " + d.tip;
    }
private:
    std::unique_ptr<ButtonAttachment> attachment;
};

//==============================================================================
// One module panel: power button, title, and a control for every param of the module.
class ModulePanel : public juce::Component
{
public:
    ModulePanel(juce::AudioProcessorValueTreeState& apvts, const juce::String& moduleName, TipMap* tips);

    void paint(juce::Graphics&) override;
    void paintOverChildren(juce::Graphics&) override;
    void resized() override;
    void refresh();   // called from timer: repaint when on/off changes

private:
    float headerH() const { return (float) getHeight() * 0.14f; }

    juce::String name;
    juce::Colour colour;
    std::unique_ptr<ParamPower> power;
    std::vector<std::unique_ptr<ParamKnob>> knobs;
    std::vector<std::unique_ptr<ParamChoice>> choices;
    bool lastOn = true;
};

//==============================================================================
class PeakMeter : public juce::Component
{
public:
    void push(float lin);
    void paint(juce::Graphics&) override;
private:
    float level = 0.0f, hold = 0.0f;
};

//==============================================================================
// Vector cassette with two spinning reels; speed driven by noise activity, tape sag by wobble phase.
class ReelsGraphic : public juce::Component
{
public:
    void tick(float activity, float wobble, bool audioPresent);
    void paint(juce::Graphics&) override;
private:
    void drawReel(juce::Graphics&, float cx, float cy, float radius, float pack, float angle);
    float angleL = 0.0f, angleR = 1.0f, wob = 0.0f;
};
} // namespace rb::ui

//==============================================================================
class RetroBoxEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RetroBoxEditor(RetroBoxAudioProcessor&);
    ~RetroBoxEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseEnter(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void mouseDown(const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void updateView();
    void showPresetMenu();
    void savePreset();
    void setStatus(const juce::String&);
    void addTip(juce::Component& c, const juce::String& name, const juce::String& tip);

    RetroBoxAudioProcessor& proc;
    rb::ui::RetroLookAndFeel laf;
    juce::TooltipWindow tooltip { this, 700 };
    rb::ui::TipMap tips;

    // top bar
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, presetBtn { "Init" }, saveBtn { "Save" };
    juce::TextButton abBtn { "A" }, copyBtn { "A > B" }, undoBtn { "Undo" }, redoBtn { "Redo" };
    juce::ToggleButton viewBtn { "SIMPLE" };
    juce::ToggleButton deckBtn { "DECK" };   // editor-only page switch (not a parameter): cassette and vinyl panels in place of the six modules
    std::unique_ptr<rb::ui::ButtonAttachment> viewAttachment;

    // full view
    std::vector<std::unique_ptr<rb::ui::ModulePanel>> panels, deckPanels;
    std::unique_ptr<rb::ui::ParamKnob> kIn, kMagnitude, kFlux, kFluxRate, kMix, kOut;
    rb::ui::PeakMeter meterInFull, meterOutFull;
    rb::ui::ReelsGraphic reelsFull;

    // simple view
    std::unique_ptr<rb::ui::ParamKnob> sVhs[5], sMix, sOut;
    rb::ui::PeakMeter meterInSimple, meterOutSimple;
    rb::ui::ReelsGraphic reelsSimple;

    bool simple = false;
    juce::String statusText, defaultStatus;
    juce::String lastPresetName;
    juce::Rectangle<int> statusArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RetroBoxEditor)
};
