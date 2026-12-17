#pragma once
#include "PluginProcessor.h"

class HeadphoneRoomEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit HeadphoneRoomEditor (HeadphoneRoomProcessor&);
    ~HeadphoneRoomEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::String label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att;
    };
    void timerCallback() override;
    void setupKnob (Knob&, const char* paramId, const juce::String& label);
    void panel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title, bool active = true) const;
    void drawCurve (juce::Graphics&, juce::Rectangle<int>, const hr::Settings&);
    void drawRoom (juce::Graphics&, juce::Rectangle<int>, const hr::Settings&);
    void drawCrossfeed (juce::Graphics&, juce::Rectangle<int>, const hr::Settings&);
    void drawMeter (juce::Graphics&, juce::Rectangle<int>, float peak) const;

    HeadphoneRoomProcessor& proc;
    juce::ComboBox mode, phone, target, room;
    Knob amount, bass, presence, air, angle, distance, mix, xfeed, xcut, output;
    juce::ToggleButton headroom { "Auto headroom" }, mono { "Mono" }, swap { "Swap L/R" }, bypass { "Bypass" };
    using CA = juce::AudioProcessorValueTreeState::ComboBoxAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<CA> modeA, phoneA, targetA, roomA;
    std::unique_ptr<BA> headroomA, monoA, swapA, bypassA;
    juce::Rectangle<int> corrArea, curveArea, roomArea, diagramArea, roomInfo, xfArea, xfDiagram, bottomArea, meterArea;
    int lastMode = -1;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HeadphoneRoomEditor)
};
