#pragma once
#include "PluginProcessor.h"

class PianoView; class FretView; class MainView; class InfoView;

class TutorEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TutorEditor (TutorProcessor&);
    ~TutorEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;
private:
    void timerCallback() override;
    void stepPreset (int);
    void refreshState();

    TutorProcessor& proc;
    std::array<juce::TextButton, kft::NumExercises> tabs;
    juce::TextButton hearBtn { "Hear it" }, nextBtn { "Next question" }, resetBtn { "Reset progress" }, prev { "<" }, next { ">" };
    juce::ComboBox presetBox, keyBox, scaleBox, clefBox, tuningBox, dirBox;
    juce::ToggleButton quizBtn { "Quiz mode" }, autoLevelBtn { "Auto level" }, strictBtn { "Exact octave" }, leftyBtn { "Left-handed" },
                       autoNextBtn { "Next after correct" }, soundBtn { "Sound" };
    juce::Slider levelSlider, volumeSlider, tempoSlider;
    juce::Label keyLabel { {}, "Key" }, scaleLabel { {}, "Scale" }, clefLabel { {}, "Clef" }, tuningLabel { {}, "Tuning" }, dirLabel { {}, "Dir" },
                levelLabel { {}, "Level" }, volLabel { {}, "Volume" }, tempoLabel { {}, "Demo tempo" };
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    std::vector<std::unique_ptr<SA>> sliderAtts; std::vector<std::unique_ptr<BA>> buttonAtts; std::vector<std::unique_ptr<CA>> comboAtts;
    std::unique_ptr<MainView> mainView; std::unique_ptr<InfoView> infoView; std::unique_ptr<FretView> fretView; std::unique_ptr<PianoView> pianoView;
    juce::TextButton useKeyBtn { "Use detected key" };
    int resetArmed = 0, advance = 0, seenNote = -1, seenQuestionDone = 0, lastPreset = -1;
    float meter = 0.f;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TutorEditor)
};
