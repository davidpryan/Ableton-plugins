#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine/DrumKit.h"
#include "Presets.h"

class LiveRoomDrumsProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster
{
public:
    LiveRoomDrumsProcessor();
    ~LiveRoomDrumsProcessor() override = default;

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

    int getNumPrograms() override { return (int) lrd::factoryPresets().size(); }
    int getCurrentProgram() override { return currentFactory; }
    void setCurrentProgram(int index) override { applyFactoryPreset(index); }
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // presets (kits). Loading a kit keeps the groove, routing and hi-hat settings.
    void applyFactoryPreset(int index);
    void applyValues(const std::vector<float>& values, bool keepPerformance);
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

    // pads in the editor
    void triggerFromUi(int note, float velocity);

    // user samples, one per drum (replaces the synthesized drum)
    bool loadSample(int drum, const juce::File& file);
    void clearSample(int drum);
    juce::String sampleName(int drum) const;

    // groove MIDI export for drag and drop
    juce::File writeGrooveMidi(int grooveIndex, int bars) const;

    lrd::DrumKit& getKit() { return kit; }

private:
    static BusesProperties makeBuses();
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void gatherValues();
    void retireSamples();

    lrd::DrumKit kit;
    std::vector<juce::RangedAudioParameter*> params;
    std::vector<std::atomic<float>*> rawValues;
    std::vector<float> scratch;
    int currentFactory = 0;
    juce::String presetName { "Studio Live Room" };

    // pad hits from the UI thread
    juce::AbstractFifo padFifo { 128 };
    std::array<std::pair<int, float>, 128> padEvents {};

    // samples: the engine reads raw pointers, so retired samples are freed only after
    // the audio thread has moved on
    juce::AudioFormatManager formats;
    std::array<std::unique_ptr<lrd::SampleData>, lrd::kNumDrums> loaded;
    std::array<juce::String, lrd::kNumDrums> samplePaths;
    struct Retired { std::unique_ptr<lrd::SampleData> data; int64_t block; };
    std::vector<Retired> retired;
    std::atomic<int64_t> blockCounter { 0 };
    std::vector<float*> outPtrs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LiveRoomDrumsProcessor)
};
