#pragma once
#include "UiCommon.h"
#include "../PluginProcessor.h"

// Wave 2 panels: air band + character curves, split transient / tonal EQ, pitch-tracking bands, masking map.

class ColourPanel : public juce::Component, private juce::Timer
{
public:
    explicit ColourPanel (PrismEqProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override { repaint (curveArea); }
    PrismEqProcessor& proc;
    ui::ParamToggle airOn { "Air band" };
    ui::ParamKnob airFreq { "Air Freq" }, airGain { "Air Gain" }, airColour { "Air Colour" }, chAmount { "Curve Amount", ui::col::accent2 };
    ui::ParamCombo style;
    juce::Label styleLbl { {}, "Character curve" };
    juce::Rectangle<int> curveArea;
};

class SplitPanel : public juce::Component, private juce::Timer
{
public:
    explicit SplitPanel (PrismEqProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override { repaint(); }
    PrismEqProcessor& proc;
    ui::ParamToggle on { "Split EQ" };
    ui::ParamKnob sens { "Sensitivity" }, midF { "Mid Freq" };
    ui::ParamKnob t[3] { ui::ParamKnob ("Low", ui::col::accent2), ui::ParamKnob ("Mid", ui::col::accent2), ui::ParamKnob ("High", ui::col::accent2) };
    ui::ParamKnob n[3] { ui::ParamKnob ("Low", ui::col::blue), ui::ParamKnob ("Mid", ui::col::blue), ui::ParamKnob ("High", ui::col::blue) };
    juce::Rectangle<int> tArea, nArea;
};

class PitchPanel : public juce::Component, private juce::Timer
{
public:
    explicit PitchPanel (PrismEqProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override { repaint (readout); }
    PrismEqProcessor& proc;
    ui::ParamToggle on { "Pitch-tracking bands" };
    ui::ParamKnob speed { "Glide" }, lo { "Range Low" }, hi { "Range High" };
    ui::ParamKnob mult[prism::kPitchBands] { ui::ParamKnob ("Harmonic"), ui::ParamKnob ("Harmonic"), ui::ParamKnob ("Harmonic"), ui::ParamKnob ("Harmonic") };
    ui::ParamKnob gain[prism::kPitchBands] { ui::ParamKnob ("Gain", ui::col::accent2), ui::ParamKnob ("Gain", ui::col::accent2), ui::ParamKnob ("Gain", ui::col::accent2), ui::ParamKnob ("Gain", ui::col::accent2) };
    ui::ParamKnob q[prism::kPitchBands] { ui::ParamKnob ("Q", ui::col::blue), ui::ParamKnob ("Q", ui::col::blue), ui::ParamKnob ("Q", ui::col::blue), ui::ParamKnob ("Q", ui::col::blue) };
    juce::Rectangle<int> readout, bandArea[prism::kPitchBands];
};

class MaskPanel : public juce::Component, private juce::Timer
{
public:
    explicit MaskPanel (PrismEqProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override { repaint(); }
    PrismEqProcessor& proc;
    ui::ParamCombo scope;
    ui::ParamKnob depth { "Cut Depth" }, bands { "Cut Bands" };
    juce::TextButton apply { "Cut masked regions" };
    juce::Label scopeLbl { {}, "Compare against" }, status;
    juce::Rectangle<int> mapArea;
};
