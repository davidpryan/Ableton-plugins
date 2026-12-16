#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "UI/LookAndFeel.h"

namespace dsl::ui
{
using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
using ComboAtt = juce::AudioProcessorValueTreeState::ComboBoxAttachment;

class Knob : public juce::Component
{
public:
    Knob(DrumSynthLabProcessor& p, int paramIndex, const juce::String& label, juce::Colour colour);
    void resized() override;
    void rebind(int paramIndex, const juce::String& label, juce::Colour colour);
    void setTooltip(const juce::String& t) { slider.setTooltip(t); }
    juce::Slider slider;
    juce::Label name;
private:
    DrumSynthLabProcessor& proc;
    std::unique_ptr<SliderAtt> att;
};

// Eight pads. Click to hit and select; higher on the pad hits harder.
class PadRow : public juce::Component
{
public:
    explicit PadRow(DrumSynthLabProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void tick();
    std::function<void(int)> onSelect;
    int selected = 0;
private:
    juce::Rectangle<float> padBounds(int s) const;
    DrumSynthLabProcessor& proc;
    std::array<float, kNumSlots> glow {};
};

// The selected slot's hit, drawn as a waveform with its pitch sweep.
class WaveView : public juce::Component
{
public:
    explicit WaveView(DrumSynthLabProcessor& p) : proc(p) {}
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override { if (onClick) onClick(); }
    void refresh(int slot); // re-renders when the slot's sound changed
    std::function<void()> onClick;
private:
    DrumSynthLabProcessor& proc;
    int shownSlot = -1;
    std::vector<float> shownValues;
    std::vector<float> wave;
    float seconds = 1.0f, startHz = 0, endHz = 0;
};

class Meter : public juce::Component
{
public:
    void paint(juce::Graphics&) override;
    void push(float peak);
private:
    float level = 0, hold = 0;
    int holdTicks = 0;
};

// Drag this into Live to drop the selected slot's hit as a WAV sample.
class DragWav : public juce::Component, public juce::SettableTooltipClient
{
public:
    explicit DragWav(DrumSynthLabProcessor& p) : proc(p) { setMouseCursor(juce::MouseCursor::DraggingHandCursor); }
    void paint(juce::Graphics&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override { dragging = false; repaint(); }
    int slot = 0;
private:
    DrumSynthLabProcessor& proc;
    bool dragging = false;
};

class DrumSynthLabEditor : public juce::AudioProcessorEditor, private juce::Timer, private juce::ChangeListener
{
public:
    explicit DrumSynthLabEditor(DrumSynthLabProcessor&);
    ~DrumSynthLabEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void changeListenerCallback(juce::ChangeBroadcaster*) override { refreshPresetBox(); }
    void refreshPresetBox();
    void selectSlot(int s);
    void stepPreset(int delta);
    void savePreset();
    void importPreset();
    void showCopyMenu();

    DrumSynthLabProcessor& proc;
    LabLookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    juce::ComboBox presetBox;
    juce::TextButton prevButton { "<" }, nextButton { ">" }, saveButton { "Save" }, loadButton { "Load" };
    Meter outMeter;

    PadRow pads;
    int selected = 0;

    // selected slot
    juce::Label slotTitle, modelLabel, chokeLabel;
    juce::ComboBox modelBox, chokeBox;
    std::unique_ptr<ComboAtt> modelAtt, chokeAtt;
    juce::TextButton randomButton { "Randomize" }, copyButton { "Copy To..." }, auditionButton { "Play" };
    DragWav dragWav;
    std::vector<std::unique_ptr<Knob>> slotKnobs; // tune .. pan, then note
    WaveView wave;

    // playing and bus
    juce::ComboBox chromaticBox;
    std::unique_ptr<ComboAtt> chromaticAtt;
    juce::Label chromaticLabel;
    std::unique_ptr<Knob> glide, velSens, busDrive, busComp, output;

    std::unique_ptr<juce::FileChooser> chooser;
    juce::Array<juce::File> userFiles;
    juce::Rectangle<int> padArea, slotArea, waveArea, playArea, busArea, hintArea;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrumSynthLabEditor)
};
} // namespace dsl::ui

using DrumSynthLabEditor = dsl::ui::DrumSynthLabEditor;
