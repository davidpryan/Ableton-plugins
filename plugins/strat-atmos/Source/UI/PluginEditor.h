#pragma once
#include <map>
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/LookAndFeel.h"

namespace sa::ui
{
using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

class Knob : public juce::Component
{
public:
    Knob(StratAtmosProcessor& p, int paramIndex, const juce::String& label, juce::Colour colour);
    void resized() override;
    juce::Slider slider;
    juce::Label name;

private:
    std::unique_ptr<SliderAtt> att;
};

// A section on/off switch bound to a bool parameter.
class Toggle : public juce::TextButton
{
public:
    Toggle(StratAtmosProcessor& p, int paramIndex, const juce::String& text, juce::Colour colour);

private:
    std::unique_ptr<ButtonAtt> att;
};

class Choice : public juce::ComboBox
{
public:
    Choice(StratAtmosProcessor& p, int paramIndex);

private:
    std::unique_ptr<ComboAtt> att;
};

// Frequency response of the current cabinet.
class CabView : public juce::Component
{
public:
    void paint(juce::Graphics&) override;
    void setResponse(std::vector<float> db) { if (db != response) { response = std::move(db); repaint(); } }
    juce::String caption;

private:
    std::vector<float> response;
};

class TunerView : public juce::Component
{
public:
    void paint(juce::Graphics&) override;
    void setReading(const sa::TunerReading& r);

private:
    sa::TunerReading reading;
    float shownCents = 0;
    int holdTicks = 0;
};

class Meter : public juce::Component
{
public:
    void paint(juce::Graphics&) override;
    void push(float peak);
    juce::String label;

private:
    float level = 0, hold = 0;
    int holdTicks = 0;
};

// Valve glow that follows how hard the power amp is driven.
class DriveGlow : public juce::Component
{
public:
    void paint(juce::Graphics&) override;
    void push(float v) { const float n = juce::jlimit(0.0f, 1.0f, v * 2.2f); if (std::abs(n - level) > 0.004f) { level = n; repaint(); } }

private:
    float level = 0;
};

class StratAtmosEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit StratAtmosEditor(StratAtmosProcessor&);
    ~StratAtmosEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct Section
    {
        juce::String title;
        juce::Colour colour;
        juce::Rectangle<int> bounds;
        bool stomp = false; // drawn as a pedal inside the pedalboard
    };
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refreshPresetBox(); }
    void refreshPresetBox();
    void stepPreset(int delta);
    void savePreset();
    void importPreset();
    void loadIR();
    void syncAmpBox();

    StratAtmosProcessor& proc;
    StratLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "Save" }, loadButton { "Load" };
    TunerView tuner;
    Meter inMeter, outMeter;

    std::vector<Section> sections;
    std::vector<std::unique_ptr<Knob>> knobs;
    std::vector<std::unique_ptr<Toggle>> toggles;
    std::vector<std::unique_ptr<Choice>> choices;
    std::vector<std::unique_ptr<juce::Label>> labels;

    Knob* knobFor(int param) const;
    Toggle* toggleFor(int param) const;
    Choice* choiceFor(int param) const;
    std::map<int, Knob*> knobMap;
    std::map<int, Toggle*> toggleMap;
    std::map<int, Choice*> choiceMap;

    // one menu for every amp model: classic models set amp_model (and amp_hg Off), high-gain models set amp_hg
    juce::ComboBox ampBox;
    std::vector<std::pair<juce::Rectangle<int>, juce::Rectangle<int>>> arrows;

    juce::TextButton loadIRButton { "Load IR..." };
    CabView cabView;
    DriveGlow glow;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Array<juce::File> userFiles;
    int tunerTick = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StratAtmosEditor)
};
} // namespace sa::ui

using StratAtmosEditor = sa::ui::StratAtmosEditor;
