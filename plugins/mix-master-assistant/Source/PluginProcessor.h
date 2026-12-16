#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Engine/MasterEngine.h"
#include "Engine/Assistant.h"
#include "Presets.h"

class MmaProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster, private juce::Timer
{
public:
    MmaProcessor();
    ~MmaProcessor() override;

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
    double getTailLengthSeconds() const override { return 0.1; }

    int getNumPrograms() override { return (int) mma::factoryPresets().size(); }
    int getCurrentProgram() override { return currentFactory; }
    void setCurrentProgram(int index) override { applyFactoryPreset(index); }
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // presets
    void applyFactoryPreset(int index);
    void applyValues(const std::vector<std::pair<int, float>>& values);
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

    mma::MasterEngine& getEngine() { return engine; }

    // assistant (message thread)
    void startLearning();
    void stopLearning();
    bool isLearning() const { return learning; }
    double learnSeconds() const { return engine.learnSeconds(); }
    bool hasLearned() const { return learned.valid; }
    const mma::LearnStats& getLearned() const { return learned; }
    void applyAssistant();        // suggest from the last Learn and apply it (undoable)
    bool canUndoAssist() const { return !undoValues.empty(); }
    void undoAssist();
    bool loadReference(const juce::File& file, juce::String& error);
    void clearReference();
    bool hasReference() const { return reference.valid; }
    juce::String getReferenceName() const { return referenceName; }
    const mma::LearnStats& getReference() const { return reference; }
    juce::String getAssistantText() const { return assistantText; }
    void setAssistantText(const juce::String& t) { assistantText = t; sendChangeMessage(); }

    // analyser feeds (mono sums of the input and the output)
    static constexpr int kFifoSize = 16384;
    int readInput(float* dest, int maxSamples) { return readFifo(inFifo, inData, dest, maxSamples); }
    int readOutput(float* dest, int maxSamples) { return readFifo(outFifo, outData, dest, maxSamples); }
    double getSampleRateSafe() const { return lastSampleRate.load(); }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void timerCallback() override;
    static int readFifo(juce::AbstractFifo& f, std::vector<float>& data, float* dest, int maxSamples);
    static void writeFifo(juce::AbstractFifo& f, std::vector<float>& data, const float* l, const float* r, int n);
    void gatherValues();
    static juce::String statsToString(const mma::LearnStats& s);
    static mma::LearnStats statsFromString(const juce::String& s);

    mma::MasterEngine engine;
    std::vector<juce::RangedAudioParameter*> params;
    std::vector<std::atomic<float>*> rawValues;
    std::vector<float> scratch;
    int currentFactory = 0;
    juce::String presetName { "Init" };
    std::atomic<double> lastSampleRate { 44100.0 };

    bool learning = false;
    mma::LearnStats learned, reference;
    juce::String referenceName, assistantText;
    std::vector<std::pair<int, float>> undoValues;

    juce::AbstractFifo inFifo { kFifoSize }, outFifo { kFifoSize };
    std::vector<float> inData = std::vector<float>(kFifoSize), outData = std::vector<float>(kFifoSize);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MmaProcessor)
};
