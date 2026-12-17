#pragma once
#include "PluginProcessor.h"

class GdLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
};

class GateDeEssEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit GateDeEssEditor (GateDeEssProcessor&);
    ~GateDeEssEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int);

    struct Knob { juce::Slider s; juce::Label name, value; std::unique_ptr<SA> att; };
    void addKnob (Knob&, const juce::String& id, const juce::String& title, const juce::String& tip);
    void addToggle (juce::ToggleButton&, std::unique_ptr<BA>&, const juce::String& id, const juce::String& text, const juce::String& tip);
    void addCombo (juce::ComboBox&, std::unique_ptr<CA>&, const juce::String& id, const juce::StringArray& items, const juce::String& tip);
    void paintPanel (juce::Graphics&, juce::Rectangle<float>, const juce::String& title, bool on, juce::Colour c);
    void paintGrMeter (juce::Graphics&, juce::Rectangle<float>, float grDb, float rangeDb, juce::Colour c);

    GateDeEssProcessor& proc;
    GdLookAndFeel laf;
    Knob dnAmount, dnSens, dnSmooth,
         gtThresh, gtRatio, gtRange, gtAttack, gtHold, gtRelease, gtHyst, gtHp, gtLp,
         dbAmount, dbThresh,
         dsFreq, dsWidth, dsThresh, dsRange, output;
    juce::ToggleButton dnOn, gtOn, dbOn, dsOn, dnLearn, gtListen, dsListen;
    std::unique_ptr<BA> dnOnA, gtOnA, dbOnA, dsOnA, dnLearnA, gtListenA, dsListenA;
    juce::ComboBox dnSource, gtMode, dsMode;
    std::unique_ptr<CA> dnSourceA, gtModeA, dsModeA;
    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    juce::TooltipWindow tips { this, 600 };
    juce::Label help;
    juce::Rectangle<float> pDn, pGt, pDb, pDs, pOut, spectrumArea;   // panel rectangles in pixels
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GateDeEssEditor)
};
