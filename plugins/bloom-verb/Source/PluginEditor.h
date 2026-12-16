#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <map>
#include <memory>
#include <vector>
#include "PluginProcessor.h"
#include "LookAndFeel.h"

class BloomVerbAudioProcessorEditor : public juce::AudioProcessorEditor,
                                      private juce::Timer
{
public:
    explicit BloomVerbAudioProcessorEditor (BloomVerbAudioProcessor&);
    ~BloomVerbAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseEnter (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    struct Knob;
    struct Combo;
    struct Toggle;
    struct Panel;
    struct BloomView;
    struct Meter;
    struct IrBox;
    struct PresetButton;
    struct HelpInfo { juce::String title, text; };

    void timerCallback() override;
    void setMode (int newMode);
    void showPresetMenu();
    void showDeleteMenu();
    void promptSave();
    void launchIRChooser();
    void updateHeaderState();
    void registerHelp (juce::Component& c, const juce::String& title, const juce::String& text);
    void registerParam (juce::Component& c, const juce::String& paramID);
    const HelpInfo* findHelp (juce::Component*) const;
    juce::Rectangle<int> sc (float x, float y, float w, float h) const;
    juce::Rectangle<int> statusArea() const;

    Knob*   addKnob (juce::Component& parent, const char* id, const juce::String& label);
    Combo*  addCombo (juce::Component& parent, const char* id, const juce::String& label);
    Toggle* addToggle (juce::Component& parent, const char* id, const juce::String& label);

    BloomVerbAudioProcessor& proc;
    bloom::ui::BloomLookAndFeel laf;
    juce::ComponentBoundsConstrainer constrainer;
    juce::TooltipWindow tooltip { this, 600 };

    // header
    std::unique_ptr<juce::TextButton> prevBtn, nextBtn, saveBtn, abBtn, copyBtn, undoBtn, redoBtn, helpBtn;
    std::unique_ptr<PresetButton> presetBtn;
    std::vector<std::unique_ptr<juce::TextButton>> modeBtns;
    std::unique_ptr<juce::ParameterAttachment> modeAttach;

    // content
    std::vector<std::unique_ptr<juce::Component>> owned;     // knobs, combos, toggles, panels, etc.
    std::vector<Knob*> leftKnobs, rightKnobs;
    Toggle* freezeToggle = nullptr;
    Knob *decayKnob = nullptr, *sizeKnob = nullptr, *swellTimeKnob = nullptr;
    Panel* panels[bloom::numModes] {};
    BloomView* bloomView = nullptr;
    Meter *inMeter = nullptr, *outMeter = nullptr;
    IrBox* irBox = nullptr;

    std::map<juce::Component*, HelpInfo> helpMap;
    const HelpInfo* hovered = nullptr;
    bool helpOn = false;
    int currentMode = 0;
    int lastPresetIdx = -2;
    juce::String lastPresetText;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BloomVerbAudioProcessorEditor)
};
