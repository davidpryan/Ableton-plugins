#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "UI/LookAndFeel.h"

namespace ru::ui
{
using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

class Knob : public juce::Component
{
public:
    Knob(RoomUprightProcessor& p, int paramIndex, const juce::String& label, const juce::String& tip);
    void resized() override;
    void setLabel(const juce::String& t) { name.setText(t, juce::dontSendNotification); }
    juce::Slider slider;
    juce::Label name;
private:
    std::unique_ptr<SliderAtt> att;
};

class ChoiceBox : public juce::Component
{
public:
    ChoiceBox(RoomUprightProcessor& p, int paramIndex, const juce::String& label);
    void resized() override;
    juce::ComboBox box;
    juce::Label name;
private:
    std::unique_ptr<ComboAtt> att;
};

// Name plate in the middle: instrument name, description, pedals and activity.
class NamePlate : public juce::Component
{
public:
    explicit NamePlate(RoomUprightProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    void update();
private:
    RoomUprightProcessor& proc;
    int model = -1, voices = -1; bool sustain = false; float level = 0;
};

class Section : public juce::Component
{
public:
    explicit Section(const juce::String& t) : title(t) {}
    void paint(juce::Graphics&) override;
    juce::String title;
};

class RoomUprightEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit RoomUprightEditor(RoomUprightProcessor&);
    ~RoomUprightEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refreshPresetBox(); }
    void refreshPresetBox();
    void stepPreset(int delta);
    void savePreset();
    void importPreset();
    void chooseSampleFolder();
    void updateForModel();

    RoomUprightProcessor& proc;
    RoomLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "Save" }, loadButton { "Load" };
    std::array<juce::TextButton, kNumModels> modelButtons;
    juce::TextButton folderButton { "Load sample folder..." }, clearButton { "Clear" };
    juce::Label sampleStatus;

    NamePlate plate;
    Section hammerSec { "HAMMER AND STRINGS" }, mechSec { "MECHANICS AND TUNING" }, micSec { "MICS AND ROOM" }, elecSec { "AMP AND EFFECTS" };
    std::unique_ptr<Knob> hammer, felt, dynamics, velcurve, decay, release;
    std::unique_ptr<Knob> mechanics, pedalnoise, resonance, detune, stretch, tune;
    std::unique_ptr<Knob> mic, roomsize, width, tone, level;
    std::unique_ptr<Knob> drive, tremrate, tremdepth, phaser;
    std::unique_ptr<ChoiceBox> tremmode, poly;

    juce::MidiKeyboardComponent keyboard;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Array<juce::File> userFiles;
    int shownModel = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RoomUprightEditor)
};
} // namespace ru::ui

using RoomUprightEditor = ru::ui::RoomUprightEditor;
