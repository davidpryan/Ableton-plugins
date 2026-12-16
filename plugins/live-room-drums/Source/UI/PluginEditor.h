#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/LookAndFeel.h"

namespace lrd::ui
{
using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

class Knob : public juce::Component
{
public:
    Knob(LiveRoomDrumsProcessor& p, int paramIndex, const juce::String& label, juce::Colour colour);
    void resized() override;
    void rebind(int paramIndex, const juce::String& label);
    void setTooltip(const juce::String& t) { slider.setTooltip(t); }
    juce::Slider slider;
    juce::Label name;
private:
    LiveRoomDrumsProcessor& proc;
    std::unique_ptr<SliderAtt> att;
};

// Top-down drum kit: click a drum to hit it and select it. The centre of a drum hits harder.
class KitView : public juce::Component
{
public:
    explicit KitView(LiveRoomDrumsProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void tick();
    std::function<void(int)> onSelect;
    std::function<int(int)> articulationFor; // drum -> note to play
    int selected = D_SNARE;
private:
    juce::Rectangle<float> drumBounds(int d) const;
    LiveRoomDrumsProcessor& proc;
    std::array<float, kNumDrums> glow {};
};

class Meter : public juce::Component
{
public:
    void paint(juce::Graphics&) override;
    void push(float l, float r);
private:
    float levelL = 0, levelR = 0, hold = 0;
    int holdTicks = 0;
};

// One mixer channel: level fader, mute, solo, activity.
class ChannelStrip : public juce::Component
{
public:
    ChannelStrip(LiveRoomDrumsProcessor& p, int drum);
    void paint(juce::Graphics&) override;
    void resized() override;
    void mouseDown(const juce::MouseEvent&) override { if (onSelect) onSelect(); }
    void setSelected(bool s) { if (selected != s) { selected = s; repaint(); } }
    void setActivity(float a) { if (std::abs(a - activity) > 0.01f) { activity = a; repaint(); } }
    std::function<void()> onSelect;
private:
    int drum;
    bool selected = false;
    float activity = 0;
    juce::Slider fader;
    juce::TextButton mute { "M" }, solo { "S" };
    std::unique_ptr<SliderAtt> faderAtt;
    std::unique_ptr<ButtonAtt> muteAtt, soloAtt;
};

// Drag this into Live to drop the groove as a MIDI clip.
class DragMidi : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DragMidi(LiveRoomDrumsProcessor& p) : proc(p) { setMouseCursor(juce::MouseCursor::DraggingHandCursor); }
    void paint(juce::Graphics&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override { dragging = false; }
private:
    LiveRoomDrumsProcessor& proc;
    bool dragging = false;
};

class LiveRoomDrumsEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit LiveRoomDrumsEditor(LiveRoomDrumsProcessor&);
    ~LiveRoomDrumsEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refreshPresetBox(); refreshDrumPanel(); }
    void refreshPresetBox();
    void refreshDrumPanel();
    void selectDrum(int d);
    void stepPreset(int delta);
    void savePreset();
    void importPreset();
    void loadSampleForSelected();
    int articulationNote(int drum) const;
    void layoutArticulations();

    LiveRoomDrumsProcessor& proc;
    DrumsLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "Save" }, loadButton { "Load" };
    Meter outMeter;

    KitView kitView;
    int selected = D_SNARE;
    std::array<int, kNumDrums> artChoice {};

    // selected-drum panel
    juce::Label drumTitle, sampleLabel;
    juce::TextButton drumMute { "MUTE" }, drumSolo { "SOLO" }, sampleLoad { "Load Sample" }, sampleClear { "Use Synth" };
    std::unique_ptr<ButtonAtt> drumMuteAtt, drumSoloAtt;
    juce::OwnedArray<juce::TextButton> artButtons;
    std::array<std::unique_ptr<Knob>, kNumDrumParams - 2> drumKnobs;

    std::array<std::unique_ptr<ChannelStrip>, kNumDrums> strips;

    // mics and master
    std::unique_ptr<Knob> close, oh, room, roomSize, roomCrush, roomTone, ohWidth, bleed, glue, output;
    std::array<float, kNumStems> stemLevel {};

    // groove
    juce::ComboBox grooveBox;
    juce::TextButton playButton { "PLAY" };
    std::unique_ptr<ComboAtt> grooveAtt;
    std::unique_ptr<ButtonAtt> playAtt;
    std::unique_ptr<Knob> grooveVel, grooveSwing;
    DragMidi dragMidi;
    int grooveStep = -1;
    bool lastFlip = false;

    // performance settings
    std::unique_ptr<Knob> humVel, humTime, velCurve;
    juce::ComboBox perspectiveBox;
    juce::TextButton sepOuts { "SEPARATE OUTS" }, hatCc { "HI-HAT CC4" };
    std::unique_ptr<ComboAtt> perspectiveAtt;
    std::unique_ptr<ButtonAtt> sepOutsAtt, hatCcAtt;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Array<juce::File> userFiles;
    juce::Rectangle<int> kitArea, drumArea, mixArea, micArea, grooveArea, perfArea, stepArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LiveRoomDrumsEditor)
};
} // namespace lrd::ui

using LiveRoomDrumsEditor = lrd::ui::LiveRoomDrumsEditor;
