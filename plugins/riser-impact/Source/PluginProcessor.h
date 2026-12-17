#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "RiserEngine.h"
#include "FactoryPresets.h"

class RiserImpactProcessor : public juce::AudioProcessor
{
public:
    RiserImpactProcessor();
    ~RiserImpactProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Riser and Impact"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 10.0; }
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

    void fire() { fireRequested.store (true); }          // UI test button (also works in the standalone)
    std::atomic<float> outLevel { 0.f }, progress { 0.f }, sweepNow { 0.f };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    static constexpr int kChunk = 512;
    void renderSegment (juce::AudioBuffer<float>&, int start, int count, bool hasInput, bool mono);
    ri::Params readParams() const;

    ri::Engine engine;
    ri::Params cur;
    juce::Reverb reverb;
    juce::SmoothedValue<float> sOut;
    double sr = 44100;
    double bpm = 120.0;
    float tmpL[kChunk] {}, tmpR[kChunk] {};
    std::atomic<bool> fireRequested { false };
    std::atomic<float> *pMode, *pLen, *pSync, *pBars, *pTension, *pCurve, *pTone, *pNoise, *pCutLo, *pCutHi, *pReso, *pWidth,
        *pDrive, *pDetune, *pSub, *pDecay, *pInput, *pRevMix, *pRevSize, *pOut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RiserImpactProcessor)
};
