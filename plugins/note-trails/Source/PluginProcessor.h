// Note Trails - a MIDI echo: an instrument plug-in with MIDI output and a preview synth.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <memory>
#include "Engine/EchoEngine.h"
#include "HostPrograms.h"
#include "Params.h"
#include "PreviewSynth.h"

class TrailsProcessor : public juce::AudioProcessor {
public:
    TrailsProcessor();

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Note Trails"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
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

    trails::Settings buildSettings() const;
    double delaySamples(double bpm, double sampleRate) const;
    juce::File createMidiExportFile() const;     // .mid in the temp dir, for Drag MIDI
    int getPresetIndex() const { return presetIndex.load(); }
    void loadPreset(int i);

    // Feedback for the editor (audio thread writes, editor reads).
    std::array<std::atomic<uint32_t>, trails::kSteps> uiFired {};   // counts note-ons per step
    std::atomic<int> uiNote { 60 }, uiVelocity { 100 };             // the last note played in

private:
    std::atomic<float>* raw(const juce::String& id) const { return apvts.getRawParameterValue(id); }
    void emit(juce::MidiBuffer& midi, juce::AudioBuffer<float>& audio, int numSamples, bool midiOut, int channel, bool synthOn);
    void releaseSent(juce::MidiBuffer&, int offset);
    void rememberKey(int note, int velocity);

    std::unique_ptr<trails::Engine> engine;
    std::unique_ptr<trails::EventList> events;
    static constexpr int kMaxInput = 2048;
    std::array<trails::InEvent, kMaxInput> input {};
    PreviewSynth synth;
    double sampleRate = 44100.0;
    std::atomic<double> lastBpm { 120.0 };
    bool wasMidiOut = true;
    int64_t clock = 0, chordStart = -100000;

    std::array<uint8_t, 128> sentChannel {};     // channel of each note we have sounding on the MIDI output (0 = none)

    // The last chord played, for MIDI export (note | velocity << 8).
    static constexpr int kMaxExport = 16;
    std::array<std::atomic<int>, kMaxExport> exportKeys {};
    std::atomic<int> numExportKeys { 0 };

    std::atomic<int> presetIndex { 0 };
    HostPrograms programs;   // last member: destroyed first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TrailsProcessor)
};
