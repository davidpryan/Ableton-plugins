#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine/StringsEngine.h"
#include "Presets.h"

class PhysicalStringsProcessor : public juce::AudioProcessor,
                                 public juce::ChangeBroadcaster
{
public:
    PhysicalStringsProcessor();
    ~PhysicalStringsProcessor() override = default;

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
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return (int) ps::factoryPresets().size(); }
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
    void setParam(int index, float plainValue);

    // on-screen keyboard and activity, for the editor
    juce::MidiKeyboardState keyboardState;
    int getActiveVoices() const { return activeVoices.load(); }
    bool isSustainDown() const { return sustainDown.load(); }
    bool isDroneRunning() const { return droneRunning.load(); }
    int getDroneRoot() const { return droneRoot.load(); }
    float getOutputLevel() const { return outputLevel.load(); }
    float getNoteLevel(int note) const { return note >= 0 && note < 128 ? noteLevel[(size_t) note].load() : 0.0f; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void gatherValues();

    ps::StringsEngine engine;
    std::vector<juce::RangedAudioParameter*> params;
    std::vector<std::atomic<float>*> rawValues;
    std::vector<float> scratch;
    std::array<float, 128> levelScratch {};
    std::array<std::atomic<float>, 128> noteLevel {};
    int currentFactory = 0;
    juce::String presetName { "Music Box" };
    std::atomic<int> activeVoices { 0 }, droneRoot { -1 };
    std::atomic<bool> sustainDown { false }, droneRunning { false };
    std::atomic<float> outputLevel { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PhysicalStringsProcessor)
};
