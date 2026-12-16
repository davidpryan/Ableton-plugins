#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "ModEngine.h"
#include "FactoryPresets.h"

class ModLabProcessor : public juce::AudioProcessor
{
public:
    ModLabProcessor();
    ~ModLabProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Mod Lab"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // user presets (plain XML files in Documents/Mod Lab/Presets)
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    std::atomic<float> outLevel { 0.f }, lfoPhase { 0.f };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    modlab::ModEngine engine;
    juce::SmoothedValue<float> sOut;
    double sr = 44100;
    std::atomic<float>*pMode, *pRate, *pDepth, *pDelay, *pFreq, *pFb, *pStages, *pStereo, *pTone, *pMix, *pOut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModLabProcessor)
};
