#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Drift.h"
#include "Slowed.h"
#include "FactoryPresets.h"

class UnderwaterProcessor : public juce::AudioProcessor
{
public:
    UnderwaterProcessor();
    ~UnderwaterProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Underwater"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 30.0; }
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

    // UI feedback
    std::atomic<float> outLevel { 0.f }, cutoffHz { 4000.f }, wobbleNow { 0.f }, resNow { 0.7f };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    static constexpr float kCentreMs = 14.f;
    uw::DelayLine line[2], line2[2];
    uw::WaterFilter filt[2];
    uw::Varispeed vari[2];
    uw::FdnReverb reverb;
    uw::Drift speedDrift[2];
    float fogLp[2] = { 0.f, 0.f }, dcX[2] = { 0.f, 0.f }, dcY[2] = { 0.f, 0.f };
    juce::SmoothedValue<float> sSpeed, sSpace, sGrit;
    uw::Drift cutDrift[2], pitchDrift[2];
    float lfoPhase = 0.f;
    juce::SmoothedValue<float> sDepth, sMix, sOut, sWidth, sTone, sRes, sWobble, sTurb, sSmear;
    double sr = 44100;
    int bufSize = 4096, latency = 617;
    std::atomic<float>*pDepth, *pCurrent, *pTurb, *pWobble, *pRes, *pTone, *pWidth, *pMix, *pSmear, *pOut, *pMode, *pSpeed, *pSpace, *pDecay, *pGrit;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (UnderwaterProcessor)
};
