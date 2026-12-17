#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <map>
#include "../PluginProcessor.h"

namespace dpui
{
    const juce::Colour bgTop (0xff15131f), bgBottom (0xff0d0c14), panel (0xff1e1b2e), panelEdge (0xff2c2845),
        textDim (0xff9a96b3), textBright (0xffeceaf7);

    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel();
        void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
        void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
        void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
        void drawComboBox (juce::Graphics&, int w, int h, bool, int, int, int, int, juce::ComboBox&) override;
        juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (13.f); }
        void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    };

    // ADSR curve drawn from the four envelope parameters
    class EnvView : public juce::Component
    {
    public:
        EnvView (juce::AudioProcessorValueTreeState&, juce::StringArray ids, juce::Colour);
        void paint (juce::Graphics&) override;
    private:
        juce::AudioProcessorValueTreeState& apvts; juce::StringArray ids; juce::Colour col;
    };

    // magnitude response of the 24 dB ladder + HPF position
    class FilterView : public juce::Component
    {
    public:
        FilterView (juce::AudioProcessorValueTreeState&, juce::Colour);
        void paint (juce::Graphics&) override;
    private:
        juce::AudioProcessorValueTreeState& apvts; juce::Colour col;
    };

    class ScopeView : public juce::Component
    {
    public:
        explicit ScopeView (DreamPolyProcessor& p) : proc (p) {}
        void paint (juce::Graphics&) override;
    private:
        DreamPolyProcessor& proc;
    };
}

class DreamPolyEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit DreamPolyEditor (DreamPolyProcessor&);
    ~DreamPolyEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    struct Knob
    {
        juce::Slider s; juce::Label name, value; juce::String pid, title; int paramIndex = -1;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    struct Combo
    {
        juce::ComboBox cb; std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> att;
    };
    struct Toggle
    {
        juce::TextButton b; std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> att;
    };
    struct Section { juce::String title; juce::Colour col; juce::Rectangle<int> bounds; };

    Knob* addKnob (const char* pid, const char* title, const char* tip, juce::Colour col);
    Combo* addCombo (const char* pid, const char* tip);
    Toggle* addToggle (const char* pid, const char* text, const char* tip, juce::Colour col);
    int paramIndexOf (const juce::String& pid) const;

    void timerCallback() override;
    void showPresetMenu();
    void stepPreset (int dir);
    void promptSave();
    void applyFactory (int index);
    void refreshPresetText();
    void placeKnobs (juce::Rectangle<int> area, std::initializer_list<const char*> ids);
    void updateModelLabels();

    DreamPolyProcessor& proc;
    dpui::LookAndFeel laf;
    juce::TooltipWindow tooltips { this, 600 };

    std::map<juce::String, std::unique_ptr<Knob>> knobs;
    std::map<juce::String, std::unique_ptr<Combo>> combos;
    std::map<juce::String, std::unique_ptr<Toggle>> toggles;
    std::vector<Section> sections;

    juce::TextButton presetButton, prevBtn { "<" }, nextBtn { ">" }, saveBtn { "Save" }, deleteBtn { "Del" }, learnBtn { "MIDI Learn" }, clearCcBtn { "Clear CCs" };
    juce::Label learnStatus, title, subtitle, modelNotes;
    int shownModel = -1;
    dpui::EnvView fEnvView, aEnvView;
    dpui::FilterView filterView;
    dpui::ScopeView scopeView;
    juce::MidiKeyboardComponent keyboard;
    float level = 0.f;
    int shownCc = -1;
    juce::String lastPresetShown;
    juce::Rectangle<int> meterArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DreamPolyEditor)
};
