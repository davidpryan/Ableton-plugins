#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "UI/LookAndFeel.h"

namespace ps::ui
{
using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

class Knob : public juce::Component
{
public:
    Knob(PhysicalStringsProcessor& p, int paramIndex, const juce::String& label, const juce::String& tip);
    void resized() override;
    void setLabel(const juce::String& t) { name.setText(t, juce::dontSendNotification); }
    void setDimmed(bool d) { slider.setEnabled(!d); name.setAlpha(d ? 0.4f : 1.0f); }
    juce::Slider slider;
    juce::Label name;
private:
    std::unique_ptr<SliderAtt> att;
};

class ChoiceBox : public juce::Component
{
public:
    ChoiceBox(PhysicalStringsProcessor& p, int paramIndex, const juce::String& label);
    void resized() override;
    juce::ComboBox box;
    juce::Label name;
private:
    std::unique_ptr<ComboAtt> att;
};

// The instrument itself, drawn per model: comb teeth, kalimba tines, harp strings, marimba bars or
// tanpura strings, each lighting up and moving while its note rings.
class InstrumentView : public juce::Component
{
public:
    explicit InstrumentView(PhysicalStringsProcessor& p) : proc(p) { levels.fill(0); }
    void paint(juce::Graphics&) override;
    void tick();

private:
    float noteLevel(int note) const { return note >= 0 && note < 128 ? levels[(size_t) note] : 0.0f; }
    float bandLevel(int lo, int hi) const;
    void drawMusicBox(juce::Graphics&, juce::Rectangle<float>);
    void drawKalimba(juce::Graphics&, juce::Rectangle<float>);
    void drawHarp(juce::Graphics&, juce::Rectangle<float>);
    void drawMarimba(juce::Graphics&, juce::Rectangle<float>);
    void drawTanpura(juce::Graphics&, juce::Rectangle<float>);
    void drawInfo(juce::Graphics&, juce::Rectangle<float>);

    PhysicalStringsProcessor& proc;
    std::array<float, 128> levels;
    int model = 0, voices = 0, droneRoot = -1; bool drone = false, sustain = false;
    float outLevel = 0, phase = 0;
};

class Section : public juce::Component
{
public:
    explicit Section(const juce::String& t) : title(t) {}
    void paint(juce::Graphics&) override;
    juce::String title;
};

class PhysicalStringsEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit PhysicalStringsEditor(PhysicalStringsProcessor&);
    ~PhysicalStringsEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refreshPresetBox(); }
    void refreshPresetBox();
    void stepPreset(int delta);
    void savePreset();
    void importPreset();
    void updateForModel();

    PhysicalStringsProcessor& proc;
    StringsLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "Save" }, loadButton { "Load" };
    std::array<juce::TextButton, kNumModels> modelButtons;

    InstrumentView view;
    Section exciterSec { "EXCITER" }, resonatorSec { "RESONATOR" }, droneSec { "DRONE" }, spaceSec { "SPACE" };
    std::unique_ptr<Knob> hardness, position, noise, velsens, release;
    std::unique_ptr<Knob> decay, damping, character, body, tune, drift;
    std::unique_ptr<Knob> droneRate;
    std::unique_ptr<Knob> reverb, roomsize, width, spread, tone, level;
    std::unique_ptr<ChoiceBox> poly, droneTuning;
    juce::TextButton droneButton { "DRONE" };
    std::unique_ptr<ButtonAtt> droneAtt;
    juce::Label droneHint;

    juce::MidiKeyboardComponent keyboard;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Array<juce::File> userFiles;
    int shownModel = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PhysicalStringsEditor)
};
} // namespace ps::ui

using PhysicalStringsEditor = ps::ui::PhysicalStringsEditor;
