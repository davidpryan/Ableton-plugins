#pragma once
#include "PluginProcessor.h"

class EarGymEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit EarGymEditor (EarGymProcessor&);
    ~EarGymEditor() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
private:
    void timerCallback() override;
    void refreshAnswerButtons();
    void stepPreset (int);
    void setExercise (int);

    EarGymProcessor& proc;
    std::array<juce::TextButton, eargym::NumExercises> tabs;
    std::array<juce::TextButton, 12> answers;
    std::array<int, 12> answerValues {};
    int numAnswers = 0, shownEx = -1, shownLevel = -1, shownSerial = -1;
    juce::TextButton playBtn { "Play" }, refBtn { "Reference" }, nextBtn { "Next" }, stopBtn { "Stop" }, resetBtn { "Reset progress" };
    juce::TextButton prev { "<" }, next { ">" };
    juce::ComboBox presetBox, sourceBox, dirBox;
    juce::ToggleButton autoLevelBtn { "Auto level" }, autoplayBtn { "Autoplay" };
    juce::Slider levelSlider, volumeSlider;
    juce::Label levelLabel { {}, "Level" }, volLabel { {}, "Volume" }, srcLabel { {}, "Source" }, dirLabel { {}, "Direction" };
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::unique_ptr<SA> levelAtt, volAtt; std::unique_ptr<BA> autoAtt, autoplayAtt; std::unique_ptr<CA> srcAtt, dirAtt;
    juce::Rectangle<int> cardArea, statsArea, statusArea;
    int resetArmed = 0, lastPreset = -1;
    float meter = 0.f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EarGymEditor)
};
