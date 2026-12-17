#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "LowEndEngine.h"
#include "FactoryPresets.h"

class LowEndLabProcessor : public juce::AudioProcessor
{
public:
    LowEndLabProcessor();
    ~LowEndLabProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Low End Lab"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // user presets (plain XML files in Documents/Low End Lab/Presets)
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    // tuning check: fundamental of the incoming low band in Hz (0 = none), called from the editor's timer
    float detectPitch (float* levelDb = nullptr) const { return engine.getTracker().analyse (levelDb); }

    std::atomic<float> outLevel { 0.f }, lowCorr { 1.f };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    lowend::LowEndEngine engine;
    juce::SmoothedValue<float> sOut;
    double sr = 44100;
    std::atomic<float> *pMonoF, *pMonoA, *pHF, *pHDrive, *pHMix, *pHTone, *pHType, *pRMix, *pRDecay, *pRF, *pRDuck, *pOut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowEndLabProcessor)
};
