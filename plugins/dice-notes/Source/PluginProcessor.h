// Dice Notes - a MIDI note randomizer: an instrument plug-in with MIDI output and a preview synth.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include "Engine/DiceEngine.h"
#include "HostPrograms.h"
#include "Params.h"
#include "PreviewSynth.h"

class DiceProcessor : public juce::AudioProcessor {
public:
    DiceProcessor();

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Dice Notes"; }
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

    dice::Settings buildSettings(double sampleRate) const;
    juce::File createMidiExportFile() const;     // the last few bars of output, for Drag MIDI
    int getPresetIndex() const { return presetIndex.load(); }
    void loadPreset(int i);

    // A rolling record of what went in and came out (audio thread writes, editor and export read).
    enum Kind { In = 0, Out = 1, Rejected = 2 };
    struct Record { double beat; int kind; bool on; int note, velocity; };
    std::vector<Record> history() const;
    double beatNow() const { return clockBeats.load(); }
    int conditionStep() const { return uiStep.load(); }

private:
    static constexpr uint32_t kHistory = 4096;
    std::atomic<float>* raw(const juce::String& id) const { return apvts.getRawParameterValue(id); }
    void record(double beat, int kind, bool on, int note, int velocity);
    void send(juce::MidiBuffer&, const dice::Event&, int offset, bool midiOut);
    void releaseSent(juce::MidiBuffer&, int offset);

    std::unique_ptr<dice::Engine> engine;
    std::unique_ptr<dice::EventList> events;
    PreviewSynth synth;
    double sampleRate = 44100.0;
    std::atomic<double> lastBpm { 120.0 }, clockBeats { 0.0 };
    std::atomic<int> uiStep { -1 };
    bool wasOn = true, wasMidiOut = true;

    std::array<uint8_t, 16 * 128> sent {};       // notes sounding on the MIDI output
    std::array<uint8_t, 16 * 128> passHeld {};   // keys passed through while the dice are off

    std::array<std::atomic<double>, kHistory> histBeat {};
    std::array<std::atomic<uint32_t>, kHistory> histData {};
    std::atomic<uint32_t> histCount { 0 };

    std::atomic<int> presetIndex { 0 };
    HostPrograms programs;   // last member: destroyed first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DiceProcessor)
};
