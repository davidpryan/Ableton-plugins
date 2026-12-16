#pragma once
#include "PluginProcessor.h"

class FlLookAndFeel : public juce::LookAndFeel_V4
{
public:
    FlLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
};

// 16 draggable step bars that write the step1..step16 parameters.
class StepBars : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit StepBars (FilterLabProcessor& p) : proc (p) { setTooltip ("Drag to draw the pattern. Double-click a bar to reset it. Greyed bars are beyond the Steps count."); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { lastIndex = -1; apply (getMouseXYRelative()); }
    void mouseDrag (const juce::MouseEvent&) override { apply (getMouseXYRelative()); }
    void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    void apply (juce::Point<int>);
    int indexAt (int x) const;
    FilterLabProcessor& proc;
    int lastIndex = -1;
};

class FilterLabEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit FilterLabEditor (FilterLabProcessor&);
    ~FilterLabEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int);

    struct Knob { juce::Slider s; juce::Label name, value; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void addKnob (Knob&, const juce::String& id, const juce::String& title, const juce::String& tip);
    struct Combo { juce::ComboBox box; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att; };
    void addCombo (Combo&, const juce::String& id, const juce::String& tip);
    void paintDisplay (juce::Graphics&, juce::Rectangle<float>);

    FilterLabProcessor& proc;
    FlLookAndFeel laf;
    Knob cutoff, res, drive, envAmt, envAtk, envRel, envSens, lfoAmt, lfoRate, lfoStereo,
         seqAmt, seqGlide, seqSteps, voiceAmt, mix, output;
    Combo mode, slope, lfoShape, lfoSync, lfoDiv, seqDiv, voice;
    StepBars bars;
    juce::TextButton randBtn { "Random" }, clearBtn { "Clear" };
    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    juce::TooltipWindow tips { this, 600 };
    juce::Label help;
    juce::Rectangle<int> displayArea, envPanel, lfoPanel, voicePanel, seqPanel, filterPanel;
    int lastSync = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterLabEditor)
};
