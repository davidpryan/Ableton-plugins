#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HostPrograms.h"
#include "Params.h"
#include "Dsp.h"
#include "PresetManager.h"

class RetroBoxAudioProcessor : public juce::AudioProcessor
{
public:
    RetroBoxAudioProcessor();
    ~RetroBoxAudioProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Retro Box"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram (int i) override { programs.select (i); }
    const juce::String getProgramName (int i) override { return programs.getName (i); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::UndoManager undo { 100 };
    juce::AudioProcessorValueTreeState apvts;
    rb::PresetManager presets;

    std::atomic<float> meterIn { 0.f }, meterOut { 0.f }, noiseActivity { 0.f }, wobblePhase { 0.5f };

private:
    rb::dsp::Engine engine[1];
    rb::dsp::EngineParams ep;
    std::vector<std::pair<std::atomic<float>*, float*>> paramMap;
    std::vector<float> scL, scR, bufL, bufR;
    HostPrograms programs;   // last member: destroyed first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RetroBoxAudioProcessor)
};
