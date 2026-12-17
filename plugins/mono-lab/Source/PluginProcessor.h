#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "MonoEngine.h"
#include "FactoryPresets.h"

class MonoLabProcessor : public juce::AudioProcessor
{
public:
    MonoLabProcessor();
    ~MonoLabProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Mono Lab"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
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

    // Step pattern: call from the message thread. Updates the engine (lock-free) and the saved state.
    void setPattern (const ml::Pattern&);
    ml::Pattern getPattern() const { return synth.getPattern(); }
    int currentStep() const { return synth.currentStep.load(); }
    float outLevel() const { return synth.outPeak.load(); }
    float cutoffNow() const { return synth.cutoffNow.load(); }

    ml::Params readParams() const;
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void handleMidi (const juce::MidiMessage&);
    void applyPatternFromState();

    ml::Synth synth;
    double sr = 44100;
    std::array<std::atomic<float>*, ml::NumParams> ptr {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MonoLabProcessor)
};
