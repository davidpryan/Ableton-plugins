#pragma once
#include "PluginProcessor.h"

// One drawbar: drag down to pull it out (louder), up to push it in. Wheel and double-click (reset) work too.
class Drawbar : public juce::Component, public juce::SettableTooltipClient
{
public:
    Drawbar (juce::RangedAudioParameter& p, int index, const juce::String& label);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
private:
    int levelAt (int y) const;
    void setLevel (int v, bool gesture);
    juce::RangedAudioParameter& param;
    juce::ParameterAttachment att;
    int index, level = 0;
    juce::String label;
};

class TonewheelEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TonewheelEditor (TonewheelProcessor&);
    ~TonewheelEditor() override = default;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int);

    struct Knob { juce::Slider s; juce::Label name, value; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void addKnob (Knob&, const juce::String& id, const juce::String& title, const juce::String& tip);
    void addChoice (juce::ComboBox&, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>&,
                    const juce::String& id, const juce::String& tip);

    TonewheelProcessor& proc;
    juce::OwnedArray<Drawbar> bars;
    Knob click, drive, horn, drum, width, rotMix, output;
    juce::ComboBox percBox, decayBox, volBox, vibBox, speedBox;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> percAtt, decayAtt, volAtt, vibAtt, speedAtt;
    juce::ToggleButton rotaryBtn { "Rotary" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> rotaryAtt;
    juce::Label percLbl, vibLbl, speedLbl;
    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    juce::TooltipWindow tips { this, 600 };
    juce::Label help;
    juce::Rectangle<int> rotorArea, barsArea;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TonewheelEditor)
};
