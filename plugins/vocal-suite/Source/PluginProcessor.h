#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <map>
#include "Parameters.h"
#include "PresetManager.h"
#include "dsp/SuiteEngine.h"

namespace vs
{
// Values the editor polls (~30 Hz) for meters and the tuner display.
struct UiTelemetry
{
    std::atomic<float> inputPeak { 0.0f };
    std::atomic<float> outputPeak { 0.0f };
    std::atomic<float> detectedHz { 0.0f };   // 0 when unvoiced
    std::atomic<float> targetHz { 0.0f };
    std::atomic<float> compGrDb { 0.0f };
    std::atomic<float> essGrDb { 0.0f };
    std::atomic<float> riderDb { 0.0f };       // current rider gain, + lifts / - lowers
    std::atomic<int> chordMask { 0 };          // pitch classes of the MIDI harmony chord
};

class VocalSuiteProcessor : public juce::AudioProcessor
{
public:
    VocalSuiteProcessor();
    ~VocalSuiteProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Vocal Suite"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::UndoManager undoManager;
    PresetManager presets;
    UiTelemetry telemetry;

private:
    float getValue (const char* id) const;
    dsp::SuiteParams readParams() const;

    dsp::SuiteEngine engine;
    // Looked up with String == const char* comparisons, so the audio thread never builds a juce::String
    // (a std::map<String> lookup from a const char* allocates a temporary String on every call).
    std::vector<std::pair<juce::String, std::atomic<float>*>> raw;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalSuiteProcessor)
};
} // namespace vs
