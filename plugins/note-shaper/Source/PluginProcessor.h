// Note Shaper - filters and reshapes incoming notes: an instrument plug-in with MIDI output and a preview synth.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <memory>
#include "Engine/ShaperEngine.h"
#include "HostPrograms.h"
#include "Params.h"
#include "PreviewSynth.h"

class ShaperProcessor : public juce::AudioProcessor {
public:
    ShaperProcessor();

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Note Shaper"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram(int i) override { programs.select(i); }
    const juce::String getProgramName(int i) override { return programs.getName(i); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboard;            // the on-screen keys

    shaper::Settings buildSettings() const;
    int getPresetIndex() const { return presetIndex.load(); }
    void loadPreset(int i);
    void clearHeld() { clearRequest = true; }

    // The latest key presses, for the display (audio thread writes, editor reads).
    // Packed as inNote | inVel<<8 | (outNote+1)<<16 | outVel<<24; accepted in bit 32.
    static constexpr int kTrail = 24;
    std::array<std::atomic<uint64_t>, kTrail> uiTrail {};
    std::atomic<uint32_t> uiCount { 0 };
    std::atomic<int> uiSounding { 0 };

private:
    float raw(const char* id) const { return apvts.getRawParameterValue(id)->load(); }
    void emit(juce::MidiBuffer&, juce::AudioBuffer<float>&, int numSamples, bool synthOn);
    void track(const juce::MidiMessage&);
    void flush(juce::MidiBuffer&, int offset);   // note-offs for everything we have sounding

    shaper::Engine engine;
    std::unique_ptr<shaper::EventList> events;
    PreviewSynth synth;
    double sampleRate = 44100.0, bpm = 120.0;
    bool wasPlaying = false, wasActive = true;
    uint32_t seen = 0;
    int lastChannel = 1;
    std::atomic<bool> clearRequest { false };
    std::array<std::array<bool, 128>, 17> passed {};   // notes passed straight through while off

    std::atomic<int> presetIndex { 0 };
    HostPrograms programs;   // last member: destroyed first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ShaperProcessor)
};
