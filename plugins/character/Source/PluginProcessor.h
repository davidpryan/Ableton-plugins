#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine/CharacterEngine.h"
#include "Presets.h"

class CharacterProcessor : public juce::AudioProcessor,
                           public juce::ChangeBroadcaster,
                           private juce::AsyncUpdater
{
public:
    CharacterProcessor();
    ~CharacterProcessor() override { cancelPendingUpdate(); }

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.05; }

    int getNumPrograms() override { return (int) ch::factoryPresets().size(); }
    int getCurrentProgram() override { return currentFactory; }
    void setCurrentProgram(int index) override { applyFactoryPreset(index); }
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // presets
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

    ch::CharacterEngine& getEngine() { return engine; }

    // analyser feed: mono sum of the output
    static constexpr int kFifoSize = 8192;
    int readAnalyser(float* dest, int maxSamples);
    double getSampleRateSafe() const { return lastSampleRate.load(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleAsyncUpdate() override;
    void gatherValues();

    ch::CharacterEngine engine;
    std::vector<juce::RangedAudioParameter*> params;
    std::vector<std::atomic<float>*> rawValues;
    std::vector<float> scratch;
    int currentFactory = 0;
    juce::String presetName { "Init" };
    std::atomic<int> pendingLatency { 0 };
    std::atomic<double> lastSampleRate { 44100.0 };

    juce::AbstractFifo fifo { kFifoSize };
    std::vector<float> fifoData = std::vector<float>(kFifoSize);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CharacterProcessor)
};
