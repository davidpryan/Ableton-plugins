// Key Keeper - holds incoming notes to a key and scale and builds chords from single notes.
// An instrument plug-in with MIDI output and a small preview synth.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <memory>
#include "Engine/KeyEngine.h"
#include "HostPrograms.h"
#include "Params.h"
#include "PreviewSynth.h"

class KeyProcessor : public juce::AudioProcessor {
public:
    KeyProcessor();

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Key Keeper"; }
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

    kk::Settings buildSettings() const;
    int getPresetIndex() const { return presetIndex.load(); }
    void loadPreset(int i);
    void setParam(const juce::String& id, float value);     // message thread
    void toggleScaleNote(int semitonesAboveKey);            // edits become the custom scale
    void learnHeldNotes();                                  // custom scale from the keys being held

    // Feedback for the editor: bit masks of held keys and sounding notes.
    std::array<std::atomic<uint64_t>, 2> uiIn {}, uiOut {};
    std::atomic<bool> uiAlter { false }, uiSus { false }, uiReach { false };

private:
    float raw(const juce::String& id) const { return apvts.getRawParameterValue(id)->load(); }
    void publish(const kk::Settings&);
    void emit(juce::MidiBuffer&, bool synthOn);

    std::unique_ptr<kk::Router> router;
    std::unique_ptr<kk::OutList> events;
    PreviewSynth synth;
    bool wasOn = true, wasAlter = false, wasSus = false, wasReach = false;
    std::array<std::atomic<float>*, 12> customRaw {};
    std::array<std::atomic<float>*, 18> settingsRaw {};

    std::atomic<int> presetIndex { 0 };
    HostPrograms programs;   // last member: destroyed first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KeyProcessor)
};
