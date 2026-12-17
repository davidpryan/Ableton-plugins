#pragma once
#include "PluginProcessor.h"

class XRayEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit XRayEditor (XRayProcessor&);
    ~XRayEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override { repaint(); }
    void panel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title) const;
    void drawSpectrum (juce::Graphics&, juce::Rectangle<int>);
    void drawDelta (juce::Graphics&, juce::Rectangle<int>);
    void drawVerdicts (juce::Graphics&, juce::Rectangle<int>, const xr::Stats&, const xr::Stats&);
    void drawStereo (juce::Graphics&, juce::Rectangle<int>, const xr::Stats&, const xr::Stats&);
    void drawTransients (juce::Graphics&, juce::Rectangle<int>, const xr::Stats&, const xr::Stats&);
    void drawGain (juce::Graphics&, juce::Rectangle<int>, const xr::Stats&, const xr::Stats&);
    void drawTimeCalc (juce::Graphics&, juce::Rectangle<int>);
    void goniometer (juce::Graphics&, juce::Rectangle<float>, const xr::Stats&, juce::Colour);
    xr::Stats read (int side) const;

    XRayProcessor& proc;
    juce::ComboBox source, monitor;
    juce::TextButton capture { "Capture" };
    juce::ToggleButton match { "Level Match" }, freeze { "Freeze" }, hostSync { "Host tempo" }, bypass { "Bypass" };
    juce::Slider trim, bpm;
    juce::Label trimLabel, bpmLabel;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<CA> sourceA, monitorA;
    std::unique_ptr<BA> matchA, freezeA, hostA, bypassA;
    std::unique_ptr<SA> trimA, bpmA;
    juce::Rectangle<int> specArea, deltaArea;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (XRayEditor)
};
