#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine/DrumSynth.h"
#include "Presets.h"

class DrumSynthLabProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster
{
public:
    DrumSynthLabProcessor();
    ~DrumSynthLabProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }

    int getNumPrograms() override { return (int) dsl::factoryPresets().size(); }
    int getCurrentProgram() override { return currentFactory; }
    void setCurrentProgram(int index) override { applyFactoryPreset(index); }
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // kits
    void applyFactoryPreset(int index);
    void applyValues(const std::vector<float>& values);
    static juce::File userPresetDirectory();
    juce::Array<juce::File> userPresetFiles() const;
    bool saveUserPreset(const juce::File& file);
    bool loadUserPreset(const juce::File& file);
    juce::String getPresetName() const { return presetName; }

    // parameters
    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter* param(int index) const { return params[(size_t) index]; }
    float value(int index) const { return rawValues[(size_t) index]->load(); }
    void setValue(int index, float realValue);
    std::vector<float> currentValues() const;

    // slot tools
    void triggerFromUi(int slot, float velocity);
    void randomizeSlot(int slot);
    void copySlot(int from, int to);
    // Renders the slot's hit to a WAV file for dragging into Live.
    juce::File writeSlotWav(int slot) const;

    dsl::DrumSynth& getSynth() { return synth; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void gatherValues();

    dsl::DrumSynth synth;
    std::vector<juce::RangedAudioParameter*> params;
    std::vector<std::atomic<float>*> rawValues;
    std::vector<float> scratch;
    int currentFactory = 0;
    juce::String presetName { "Init Lab" };
    juce::Random random;

    // pad hits from the UI thread
    juce::AbstractFifo padFifo { 128 };
    std::array<std::pair<int, float>, 128> padEvents {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrumSynthLabProcessor)
};
