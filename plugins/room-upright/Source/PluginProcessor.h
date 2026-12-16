#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine/KeysEngine.h"
#include "Presets.h"
#include "SampleLoader.h"

class RoomUprightProcessor : public juce::AudioProcessor,
                             public juce::ChangeBroadcaster,
                             private juce::Timer
{
public:
    RoomUprightProcessor();
    ~RoomUprightProcessor() override;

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
    double getTailLengthSeconds() const override { return 3.0; }

    int getNumPrograms() override { return (int) ru::factoryPresets().size(); }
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

    // on-screen keyboard and activity
    juce::MidiKeyboardState keyboardState;
    int getActiveVoices() const { return activeVoices.load(); }
    bool isSustainDown() const { return sustainDown.load(); }
    float getOutputLevel() const { return outputLevel.load(); }

    // user samples
    SampleLoader& getSampleLoader() { return loader; }
    void loadSampleFolder(const juce::File& folder);
    void clearSamples();

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void gatherValues();
    void timerCallback() override { engine.collectGarbage(); }

    ru::KeysEngine engine;
    SampleLoader loader { engine };
    std::vector<juce::RangedAudioParameter*> params;
    std::vector<std::atomic<float>*> rawValues;
    std::vector<float> scratch;
    int currentFactory = 0;
    juce::String presetName { "Room Upright" };
    std::atomic<int> activeVoices { 0 };
    std::atomic<bool> sustainDown { false };
    std::atomic<float> outputLevel { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RoomUprightProcessor)
};
