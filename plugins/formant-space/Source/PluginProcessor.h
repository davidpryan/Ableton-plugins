#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "FormantShifter.h"
#include "FdnReverb.h"
#include "FactoryPresets.h"

class FormantSpaceProcessor : public juce::AudioProcessor
{
public:
    FormantSpaceProcessor();
    ~FormantSpaceProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Formant Space"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // user presets (plain XML files in Documents/Formant Space/Presets)
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    // meter for the UI
    std::atomic<float> outLevel { 0.f }, reverbLevel { 0.f };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    FormantShifter shifter[2];
    FdnReverb reverb;
    juce::dsp::IIR::Filter<float> hp[2];
    juce::SmoothedValue<float> sFormant, sMix, sOut, sWidth;
    double sr = 44100;
    std::atomic<float>*pFormant, *pDepth, *pSize, *pDecay, *pDamp, *pPre, *pLow, *pMix, *pWidth, *pOut, *pLink;
    float lastSize = -1, lastDecay = -1, lastDamp = -1, lastPre = -1, lastLow = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FormantSpaceProcessor)
};
