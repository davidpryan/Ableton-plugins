#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "FilterEngine.h"
#include "FactoryPresets.h"

class FilterLabProcessor : public juce::AudioProcessor
{
public:
    FilterLabProcessor();
    ~FilterLabProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Filter Lab"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // user presets (plain XML files in Documents/Filter Lab/Presets)
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    static juce::String stepId (int i) { return "step" + juce::String (i + 1); }

    // values for the editor (written on the audio thread)
    std::atomic<float> outLevel { 0.f }, modCutoff { 1000.f };
    std::atomic<int> currentStep { 0 };
    std::atomic<double> sampleRate { 44100.0 };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    filterlab::Engine engine;
    juce::SmoothedValue<float> sOut;
    double sr = 44100;
    std::atomic<float> *pMode, *pSlope, *pCutoff, *pRes, *pDrive, *pEnvAmt, *pEnvAtk, *pEnvRel, *pEnvSens,
        *pLfoAmt, *pLfoRate, *pLfoSync, *pLfoDiv, *pLfoShape, *pLfoStereo,
        *pSeqAmt, *pSeqDiv, *pSeqSteps, *pSeqGlide, *pVoice, *pVoiceAmt, *pMix, *pOut;
    std::atomic<float>* pStep[filterlab::MaxSteps] = {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FilterLabProcessor)
};
