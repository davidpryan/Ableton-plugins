#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "ConsoleEngine.h"
#include "FactoryPresets.h"

class ConsoleStripProcessor : public juce::AudioProcessor
{
public:
    ConsoleStripProcessor();
    ~ConsoleStripProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Console Strip"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    cs::Params readParams() const;     // also used by the editor for the EQ curve and transfer plot
    double getRate() const { return sr; }

    std::atomic<float> inLevel { 0.f }, outLevel { 0.f }, gateGr { 0.f }, compGr { 0.f };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    cs::Strip strip;
    double sr = 44100;
    std::array<std::atomic<float>*, cs::NumParams> ptr {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ConsoleStripProcessor)
};
