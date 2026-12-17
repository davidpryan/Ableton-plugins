#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "GateEngine.h"
#include "FactoryPresets.h"

class GateDeEssProcessor : public juce::AudioProcessor
{
public:
    GateDeEssProcessor();
    ~GateDeEssProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Gate and De-ess"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // user presets (plain XML files in Documents/Gate and De-ess/Presets)
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    // meters and displays, written on the audio thread
    std::atomic<float> inLevel { 0.f }, outLevel { 0.f }, grGate { 0.f }, grBreath { 0.f }, grDeess { 0.f }, grDenoise { 0.f };
    const gd::Denoise& denoiser() const { return engine.dn; }
    bool hasNoiseProfile() const { return engine.dn.hasProfile(); }

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void stopLearning();

    gd::Engine engine;
    double sr = 44100;
    std::atomic<float> *pDnOn, *pDnAmount, *pDnSens, *pDnSmooth, *pDnSource, *pDnLearn,
        *pGtOn, *pGtMode, *pGtThresh, *pGtRatio, *pGtRange, *pGtAttack, *pGtHold, *pGtRelease, *pGtHyst, *pGtHp, *pGtLp, *pGtListen,
        *pDbOn, *pDbAmount, *pDbThresh,
        *pDsOn, *pDsMode, *pDsFreq, *pDsWidth, *pDsThresh, *pDsRange, *pDsListen, *pOut;

    // noise profile handed over from the message thread (state restore) to the audio thread
    juce::SpinLock pendingLock;
    std::vector<float> pendingProfile;
    std::atomic<bool> hasPending { false };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GateDeEssProcessor)
};
