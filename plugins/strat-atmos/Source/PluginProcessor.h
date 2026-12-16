#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine/StratEngine.h"
#include "Engine/Tuner.h"
#include "Presets.h"

class StratAtmosProcessor : public juce::AudioProcessor,
                            public juce::ChangeBroadcaster,
                            private juce::AsyncUpdater,
                            private juce::Timer
{
public:
    StratAtmosProcessor();
    ~StratAtmosProcessor() override;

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
    double getTailLengthSeconds() const override { return 20.0; }

    int getNumPrograms() override { return (int) sa::factoryPresets().size(); }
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

    // user impulse response (message thread)
    bool loadImpulseResponse(const juce::File& file, juce::String& error);
    juce::String getUserIRName() const { return userIRName; }
    bool hasUserIR() const { return !userIR.empty(); }
    std::vector<float> getCabinetResponse()
    {
        const juce::ScopedLock sl(cabLock);
        return engine.cabinetResponse();
    }

    // parameters
    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter* param(int index) const { return params[(size_t) index]; }
    float value(int index) const { return rawValues[(size_t) index]->load(); }
    void setValue(int index, float realValue);

    sa::StratEngine& getEngine() { return engine; }

    // tuner (message thread): analyses the most recent input
    sa::TunerReading readTuner();

    // keeps the cabinet IR in step with the parameters (message thread)

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void handleAsyncUpdate() override;
    void timerCallback() override;
    void gatherValues();
    void setUserIRData(const std::vector<float>& data, double rate, const juce::String& name);

    sa::StratEngine engine;
    std::vector<juce::RangedAudioParameter*> params;
    std::vector<std::atomic<float>*> rawValues;
    std::vector<float> scratch;
    int currentFactory = 0;
    juce::String presetName { "Init" };
    std::atomic<int> pendingLatency { 0 };
    std::atomic<bool> prepared { false };
    juce::CriticalSection cabLock; // the timer, prepareToPlay and IR loading all touch the cabinet
    juce::AudioBuffer<float> monoScratch;

    // user IR as loaded, kept for the session state
    std::vector<float> userIR;
    double userIRRate = 48000;
    juce::String userIRName;

    // tuner ring buffer: input decimated by 2
    static constexpr int kTunerSize = 8192;
    std::vector<float> tunerRing = std::vector<float>(kTunerSize, 0.0f);
    std::atomic<int> tunerWrite { 0 };
    float tunerAcc = 0;
    int tunerPhase = 0;
    std::atomic<double> tunerRate { 24000.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(StratAtmosProcessor)
};
