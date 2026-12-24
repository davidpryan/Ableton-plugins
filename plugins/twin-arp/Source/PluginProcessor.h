// Twin Arp - two polyphonic arpeggiators on one chord: an instrument plug-in with MIDI output and a preview synth.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>
#include <atomic>
#include <memory>
#include "Engine/TwinEngine.h"
#include "HostPrograms.h"
#include "Params.h"
#include "PreviewSynth.h"

class TwinProcessor : public juce::AudioProcessor {
public:
    TwinProcessor();

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    using AudioProcessor::processBlockBypassed;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Twin Arp"; }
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

    twin::Settings buildSettings() const;
    juce::File createMidiExportFile() const;     // .mid in the temp dir, for Drag MIDI
    int getPresetIndex() const { return presetIndex.load(); }
    void loadPreset(int i);

    // Feedback for the editor (audio thread writes, editor reads).
    std::array<std::atomic<int>, twin::kArps> uiStep { { -1, -1 } };
    std::atomic<int> lastKey { -1 }, keyCount { 0 };     // for Learn

private:
    std::atomic<float>* raw(const juce::String& id) const { return apvts.getRawParameterValue(id); }
    void emit(juce::MidiBuffer&, juce::AudioBuffer<float>&, int numSamples, bool midiOut, bool synthOn);
    void releaseSent(juce::MidiBuffer&, int offset);
    void clearUi() { for (auto& s : uiStep) s = -1; }

    // Parameter pointers, looked up once so the audio thread never builds strings.
    struct ArpParams {
        std::atomic<float> *on, *low, *high, *rate, *direction, *octaves, *repeat, *hold, *stepsOn, *steps,
                           *patternOn, *velocityOn, *shift, *transpose, *gate, *shuffle, *channel;
        std::array<std::atomic<float>*, twin::kSteps> velocity, cells;
    };
    std::array<ArpParams, twin::kArps> params {};

    twin::Engine engine;
    std::unique_ptr<twin::EventList> events;
    std::array<PreviewSynth, 2> synths;          // one tone colour per arpeggiator
    double sampleRate = 44100.0;
    std::atomic<double> lastBpm { 120.0 };
    bool wasPlaying = false, wasMidiOut = true;

    std::array<std::array<uint8_t, 128>, 16> sent {};     // notes we have sounding on the MIDI output

    // The last non-empty chord, for MIDI export (note | velocity << 8).
    std::array<std::atomic<int>, twin::kMaxKeys> exportKeys {};
    std::atomic<int> numExportKeys { 0 };
    std::array<uint8_t, 128> heldVelocity {};

    std::atomic<int> presetIndex { 0 };
    HostPrograms programs;   // last member: destroyed first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TwinProcessor)
};
