#pragma once
#include "UIKit.h"

class VaLeadEditor : public juce::AudioProcessorEditor, private juce::ChangeListener, private juce::Timer
{
public:
    explicit VaLeadEditor(VaLeadProcessor&);
    ~VaLeadEditor() override;
    void paint(juce::Graphics&) override;
    void resized() override;

private:
    struct Page : public juce::Component
    {
        std::vector<std::unique_ptr<juce::Component>> owned;
        void paint(juce::Graphics&) override {}
    };
    class Builder;
    void buildSoundPage(Page&);
    void buildModPage(Page&);
    void buildArpPage(Page&);
    void buildFxPage(Page&);
    void showTab(int index);
    void showPresetMenu();
    void stepPreset(int dir);
    void askSavePreset();
    void changeListenerCallback(juce::ChangeBroadcaster*) override { presetButton.setButtonText(proc.getPresetName()); }
    void timerCallback() override;

    VaLeadProcessor& proc;
    vaui::VaLookAndFeel laf;
    juce::Component content;
    Page soundPage, modPage, arpPage, fxPage;
    juce::OwnedArray<juce::TextButton> tabs;
    juce::TextButton presetButton, prevButton { "<" }, nextButton { ">" }, saveButton { "Save" };
    std::unique_ptr<vaui::Knob> masterKnob;
    std::unique_ptr<vaui::ScopeView> scope;
    std::unique_ptr<vaui::MeterView> meter;
    juce::MidiKeyboardComponent keyboard;
    juce::Label voiceLabel, logo, tagline;
    juce::ComponentBoundsConstrainer constrainer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VaLeadEditor)
};
