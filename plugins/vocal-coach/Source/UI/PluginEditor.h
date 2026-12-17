#pragma once
#include "../PluginProcessor.h"

class VocalCoachEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit VocalCoachEditor (VocalCoachProcessor&);
    ~VocalCoachEditor() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    void timerCallback() override;
    void toggleRun();
    void stepPreset (int);
    void drawRoll (juce::Graphics&, juce::Rectangle<int>);
    void drawTuner (juce::Graphics&, juce::Rectangle<int>);
    void drawScore (juce::Graphics&, juce::Rectangle<int>);
    void drawRange (juce::Graphics&, juce::Rectangle<int>);
    void drawTechnique (juce::Graphics&, juce::Rectangle<int>);
    float semiToY (float semi, juce::Rectangle<float> r) const;

    VocalCoachProcessor& proc;
    juce::ComboBox presetBox, modeBox, exerciseBox, rangeBox;
    juce::TextButton prevBtn { "<" }, nextBtn { ">" }, runBtn { "Start" }, fitBtn { "Fit exercise to my range" },
                     resetRangeBtn { "Reset range" }, resetScoreBtn { "Reset score" };
    juce::ToggleButton guideBtn { "Guide tone" }, octaveBtn { "Octave tolerant" }, loopBtn { "Loop" }, monitorBtn { "Monitor input" };
    juce::Slider rootSlider, tempoSlider, tolSlider, guideVolSlider, trimSlider, gateSlider;
    juce::Label rootLabel { {}, "Root" }, tempoLabel { {}, "Tempo" }, tolLabel { {}, "Tolerance" },
                guideVolLabel { {}, "Guide vol" }, trimLabel { {}, "Input trim" }, gateLabel { {}, "Gate" }, rangeLabel { {}, "Voice range" };
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SA> rootAtt, tempoAtt, tolAtt, guideVolAtt, trimAtt, gateAtt;
    std::unique_ptr<BA> guideAtt, octaveAtt, loopAtt, monitorAtt;
    std::unique_ptr<CA> modeAtt, exerciseAtt, rangeAtt;

    juce::Rectangle<int> rollArea, tunerArea, scoreArea, rangeArea, techArea, tipArea;
    float viewLo = 48.f, viewHi = 72.f, meterPeak = -120.f;
    int lastPreset = -1, shownExercise = -1;
    bool showResult = false;
    float shownBest = 0.f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalCoachEditor)
};
