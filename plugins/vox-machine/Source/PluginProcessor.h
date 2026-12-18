#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine/VoxEngine.h"
#include "Presets.h"

class VoxMachineProcessor : public juce::AudioProcessor
{
public:
    VoxMachineProcessor();
    ~VoxMachineProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return (int) vm::factoryPresets().size(); }
    int getCurrentProgram() override { return currentPreset.load(); }
    void setCurrentProgram (int index) override { applyFactoryPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void applyFactoryPreset (int index);
    // Plays a note on the internal synth from the editor's keyboard strip.
    void previewNote (int note, bool on);

    juce::AudioProcessorValueTreeState apvts;
    vm::VoxEngine engine;
    std::atomic<int> currentPreset { 0 };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    vm::ParamValues readParams() const;

    std::array<std::atomic<float>*, vm::NumParams> raw {};
    vm::ParamValues lastParams {};
    bool paramsValid = false;
    juce::AudioBuffer<float> scratch;
    // editor keyboard -> audio thread, lock-free (note | 0x100 when on)
    juce::AbstractFifo previewFifo { 64 };
    std::array<int, 64> previewQueue {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VoxMachineProcessor)
};
