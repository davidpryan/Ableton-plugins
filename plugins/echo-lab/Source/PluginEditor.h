#pragma once
#include "PluginProcessor.h"

class ElLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ElLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int, juce::ComboBox&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
};

// Shows the echo train the current settings produce, and the live output level.
class EchoTrainView : public juce::Component
{
public:
    explicit EchoTrainView (EchoLabProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
private:
    EchoLabProcessor& proc;
};

class EchoLabEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EchoLabEditor (EchoLabProcessor&);
    ~EchoLabEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int);

    struct Knob
    {
        juce::Slider s; juce::Label name, value;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    Knob& addKnob (const juce::String& id, const juce::String& title, const juce::String& tip);
    void addCombo (juce::ComboBox&, std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment>&, const juce::String& id, const juce::String& tip);
    void addToggle (juce::ToggleButton&, std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment>&, const juce::String& id, const juce::String& tip);
    void layoutKnobs (std::initializer_list<const char*> ids, juce::Rectangle<int> area);
    Knob* find (const juce::String& id);

    EchoLabProcessor& proc;
    ElLookAndFeel laf;
    EchoTrainView train;
    std::vector<std::pair<juce::String, std::unique_ptr<Knob>>> knobs;

    juce::ComboBox style, mode, pattern, note, gateDiv, gateLen, gateTarget;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> styleA, modeA, patternA, noteA, gateDivA, gateLenA, gateTargetA;
    juce::ToggleButton sync { "Sync" }, freeze { "Freeze" }, reverse { "Reverse" }, gate { "Gate" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> syncA, freezeA, reverseA, gateA;
    juce::ToggleButton head1 { "Head 1" }, head2 { "Head 2" }, head3 { "Head 3" }, throwOnly { "Throw Only" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> head1A, head2A, head3A, throwOnlyA;
    juce::TextButton throwBtn { "THROW" };
    juce::uint32 throwOffAt = 0;
    juce::ToggleButton steps[16];
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> stepA[16];

    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    juce::TooltipWindow tips { this, 600 };
    juce::Rectangle<int> pDelay, pTone, pMotion, pDuck, pPitch, pGate, pTrain, pTaps, pShift, pThrow;
    int litStep = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EchoLabEditor)
};
