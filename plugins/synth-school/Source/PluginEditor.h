#pragma once
#include <map>
#include "PluginProcessor.h"

class SsLookAndFeel : public juce::LookAndFeel_V4
{
public:
    SsLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return juce::Font (juce::FontOptions (juce::jmin (13.f, (float) b.getHeight() * 0.55f))); }
};

// The right-hand school panel: lessons, challenges and preset explainers.
class SchoolPanel : public juce::Component
{
public:
    explicit SchoolPanel (SynthSchoolProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void refresh();                                        // called by the editor timer
    std::function<void (const std::vector<juce::String>&)> onHighlight;
    std::vector<juce::String> currentHighlights() const;

private:
    void setTab (int);
    void fillLessonBox();
    void selectLesson (int, bool applyStart);

    SynthSchoolProcessor& proc;
    juce::TextButton tabs[3];
    juce::ComboBox lessonBox, challengeBox;
    juce::TextButton restart { "Restart lesson" }, nextLesson { "Next lesson" };
    juce::TextButton hearTarget { "Hear target" }, hearMine { "Play mine" }, check { "Check my sound" };
    ss::MatchResult result; int resultFor = -1;
    int lastMask = -1, lastTab = -1, lastPreset = -2, lastLesson = -1;
    std::vector<juce::String> lastHighlights;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SchoolPanel)
};

class SchoolBody : public juce::Component, private juce::Timer
{
public:
    explicit SchoolBody (SynthSchoolProcessor&);
    ~SchoolBody() override;
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;

    static constexpr int kW = 1060, kH = 648;

private:
    void timerCallback() override;
    void refreshPresetMenu();
    void stepPreset (int);

    struct Knob { juce::Slider s; juce::Label name, value; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    struct Toggle { juce::ToggleButton b; std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att; };
    struct Combo { juce::ComboBox c; juce::Label name; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att; };
    struct Section { juce::String title; juce::Colour colour; juce::Rectangle<int> bounds; };

    Knob& knob (const char* id, juce::Colour c);
    Toggle& toggle (const char* id, juce::Colour c);
    Combo& combo (const char* id);
    void placeKnob (const char* id, juce::Rectangle<int> cell);
    void placeCombo (const char* id, juce::Rectangle<int> cell);
    void drawFilterPlot (juce::Graphics&, juce::Rectangle<float>);
    void drawEnvPlot (juce::Graphics&, juce::Rectangle<float>);
    void drawScope (juce::Graphics&, juce::Rectangle<float>);
    void drawFlow (juce::Graphics&, juce::Rectangle<float>);
    int stageAt (juce::Point<int>) const;

    SynthSchoolProcessor& proc;
    SsLookAndFeel laf;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Toggle>> toggles;
    std::vector<std::unique_ptr<Combo>> combos;
    std::map<juce::String, juce::Component*> byId;      // parameter id -> its control
    std::map<juce::Component*, juce::String> idOf;
    std::vector<Section> sections;
    juce::Rectangle<int> flowArea, filterArea, envArea, scopeArea;
    juce::Rectangle<int> flowBox[4];

    juce::ComboBox presetBox; juce::TextButton prev { "<" }, next { ">" }, save { "Save" };
    SchoolPanel panel;
    juce::MidiKeyboardComponent keys;
    juce::String helpText;
    std::vector<juce::String> highlights, hoverStage;
    juce::Colour cOsc { 0xff7fe08a }, cFlt { 0xffe8c547 }, cAmp { 0xff6cc5d9 }, cLfo { 0xffd96ab5 }, cOut { 0xff9b8be0 };
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SchoolBody)
};

class SynthSchoolEditor : public juce::AudioProcessorEditor
{
public:
    explicit SynthSchoolEditor (SynthSchoolProcessor&);
    ~SynthSchoolEditor() override;
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff0f1416)); }
    void resized() override;
private:
    SchoolBody body;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthSchoolEditor)
};
