#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "../PluginProcessor.h"

namespace vmui
{
class VoxLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VoxLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool over, bool down) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox& b) override { return juce::Font (juce::FontOptions (b.getHeight() > 27 ? 14.0f : 12.0f)); }
    void positionComboBoxText (juce::ComboBox& b, juce::Label& l) override { l.setBounds (3, 1, b.getWidth() - 20, b.getHeight() - 2); l.setFont (getComboBoxFont (b)); }
    juce::Font getTextButtonFont (juce::TextButton&, int) override { return juce::Font (juce::FontOptions (13.5f, juce::Font::bold)); }
    juce::Label* createSliderTextBox (juce::Slider&) override;

    static const juce::Colour bg, panel, panelEdge, text, dim, accent, accent2, warm;
};

// The spectral view: vocoder band levels or the talkbox's vocal-tract envelope, plus meters and notes.
class SpectrumView : public juce::Component
{
public:
    explicit SpectrumView (VoxMachineProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void tick();

private:
    VoxMachineProcessor& proc;
    std::array<float, vm::VoxEngine::kDisplayBands> bars {};
    std::array<float, vm::VoxEngine::kDisplayBands> peaks {};
    int count = 20;
    float voice = 0, carrier = 0, out = 0, tracked = 0;
    juce::String notesText;
};
} // namespace vmui

class VoxMachineEditor : public juce::AudioProcessorEditor,
                         private juce::Timer,
                         private juce::MidiKeyboardState::Listener
{
public:
    explicit VoxMachineEditor (VoxMachineProcessor&);
    ~VoxMachineEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    static constexpr int kW = 1000, kH = 650;

    struct Control
    {
        juce::String id;
        std::unique_ptr<juce::Slider> slider;
        std::unique_ptr<juce::ComboBox> combo;
        std::unique_ptr<juce::ToggleButton> toggle;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> cAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bAtt;
        juce::Component* main() const;
    };
    struct Panel
    {
        juce::String title;
        std::vector<juce::String> ids; // 8 slots, "" = empty
        juce::Rectangle<int> bounds;
    };

    void timerCallback() override;
    void handleNoteOn (juce::MidiKeyboardState*, int, int note, float) override;
    void handleNoteOff (juce::MidiKeyboardState*, int, int note, float) override;
    Control& addControl (const juce::String& id);
    Control* find (const juce::String& id);
    void buildPresetMenu();
    void setChoice (const char* id, int index);
    void layoutContent();
    void updateRelevance();

    VoxMachineProcessor& proc;
    vmui::VoxLookAndFeel lnf;
    juce::Component content;
    vmui::SpectrumView spectrum;
    std::vector<std::unique_ptr<Control>> controls;
    std::vector<Panel> panels;
    juce::ComboBox presetBox;
    juce::TextButton prevPreset { "<" }, nextPreset { ">" };
    std::array<juce::TextButton, 3> modeButtons, carrierButtons;
    juce::MidiKeyboardState keyState;
    juce::MidiKeyboardComponent keyboard { keyState, juce::MidiKeyboardComponent::horizontalKeyboard };
    juce::String hint, carrierHelp;
    int shownPreset = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxMachineEditor)
};
