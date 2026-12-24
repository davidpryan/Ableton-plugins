// Arp Weaver - a two-layer chord arpeggiator: an instrument plug-in with MIDI output and a preview synth.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <memory>
#include "Engine/WeaveEngine.h"
#include "HostPrograms.h"
#include "Params.h"
#include "PreviewSynth.h"

class WeaverProcessor : public juce::AudioProcessor {
public:
    WeaverProcessor();

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Arp Weaver"; }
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

    weave::Settings buildSettings() const;
    juce::File createMidiExportFile() const;     // .mid in the temp dir, for Drag MIDI
    int getPresetIndex() const { return presetIndex.load(); }
    void loadPreset(int i);

    void randomize();                            // new pattern, shape and variation for the sections that are on
    void clearHeld() { clearRequest = true; }
    weave::Chord lastChord() const;              // the chord now held, or the last one that was

    // Feedback for the editor (audio thread writes, editor reads).
    std::atomic<int> uiStep { -1 }, uiCycle { 0 }, uiKeys { 0 };

private:
    std::atomic<float>* raw(const juce::String& id) const { return apvts.getRawParameterValue(id); }
    void emit(juce::MidiBuffer& midi, juce::AudioBuffer<float>& audio, int numSamples, bool midiOut, bool synthOn);
    void publish();
    void releaseSent(juce::MidiBuffer&, int offset);

    weave::Engine engine;
    std::unique_ptr<weave::EventList> events;
    PreviewSynth synth;
    double sampleRate = 44100.0;
    std::atomic<double> lastBpm { 120.0 };
    bool wasPlaying = false, wasOn = true, wasMidiOut = true;

    std::array<uint8_t, 128> sentChannel {};     // channel of each note we have sounding on the MIDI output (0 = none)
    std::array<uint8_t, 128> passHeld {};        // velocity of keys passed through while the arpeggiator is off

    // The last non-empty set of keys, for MIDI export (note | velocity << 8).
    std::array<std::atomic<int>, weave::kMaxKeys> exportKeys {};
    std::atomic<int> numExportKeys { 0 };

    std::atomic<int> presetIndex { 0 };
    std::atomic<bool> clearRequest { false };
    HostPrograms programs;   // last member: destroyed first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WeaverProcessor)
};
