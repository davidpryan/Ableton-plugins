// Riff Mutator - processor: a MIDI pattern mutator, an instrument plug-in with MIDI output.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <functional>
#include <memory>
#include <vector>
#include "Engine/MutatorEngine.h"
#include "HostPrograms.h"
#include "PreviewSynth.h"

enum RunMode { RunTransport, RunTransportKeys, RunKeys, RunFree };
enum RecordMode { RecordOff, RecordStep, RecordLive };

class MutatorProcessor : public juce::AudioProcessor {
public:
    MutatorProcessor();
    ~MutatorProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Riff Mutator"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram(int i) override { programs.select(i); }
    const juce::String getProgramName(int i) override { return programs.getName(i); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    // ---- pattern data (message thread) ----
    std::unique_ptr<rm::Bank> snapshot() const;
    void checkpoint();                                         // remember the bank for undo
    void modify(const std::function<void(rm::Bank&)>& fn);     // change without a new undo step
    void edit(const std::function<void(rm::Bank&)>& fn) { checkpoint(); modify(fn); }
    void editSlot(const std::function<void(rm::Pattern&)>& fn);
    void undo();
    void redo();
    uint32_t bankRevision() const { return version.load(); }
    int selectedSlot() const;
    void setValue(const juce::String& id, float value);
    rm::Amounts amounts() const;                               // from parameters (any thread)
    rm::PlaySettings playSettings() const;
    uint32_t shownSeed() const;                                // the seed being heard

    // ---- mutation ----
    void mutateAgain();                                        // first press: switch mutation on; then a new seed
    void stepSeed(int delta);
    void setMutating(bool on);
    void keepInSlot(int slot);                                 // freeze what you hear into a slot
    int nextFreeSlot() const;

    // ---- recording ----
    void setRecordMode(int mode);
    int recordMode() const { return recMode.load(); }
    int recordCursor() const { return cursor.load(); }
    void recordRest();
    void recordTie();
    void recordDelete();
    void clearSlot();

    // ---- presets and files ----
    void loadPreset(int index);                                // factory riff into the selected slot
    juce::String presetName() const { return currentPreset; }
    bool saveFile(const juce::File& f);
    bool loadFile(const juce::File& f);
    bool importMidi(const juce::File& f);                      // a MIDI clip becomes the selected slot
    juce::File createMidiExportFile() const;

    // ---- live feedback ----
    std::atomic<int> playStep { -1 }, playSlot { 0 };
    std::atomic<uint32_t> playSeed { 1 };
    std::atomic<bool> running { false };

private:
    void applyState(const juce::XmlElement& xml);
    void handleRecording(const juce::MidiBuffer& input, double beat, double beatsPerSample);
    void runPlayer(const rm::Amounts&, const rm::PlaySettings&, double beat, double beatsPerSample, int numSamples);

    mutable juce::SpinLock lock;            // guards shared and recorder
    std::unique_ptr<rm::Bank> shared, playBank;
    std::atomic<uint32_t> version { 1 };
    uint32_t playVersion = 0;
    std::vector<std::unique_ptr<rm::Bank>> undoStack, redoStack;
    rm::Recorder recorder;
    std::atomic<int> recMode { RecordOff }, cursor { 0 };

    struct RecEvent { int note = 0, velocity = 0, offset = 0; bool on = false; };
    std::array<RecEvent, 128> recQueue {};
    int recQueued = 0;

    rm::Player player;
    std::unique_ptr<rm::EventList> events, scratch;
    rm::Amounts lastAmounts;
    PreviewSynth synth;
    double sampleRate = 44100.0, internalBeat = 0.0, expectedBeat = -1.0;
    bool wasActive = false, prevMidiOut = true;
    int lastRun = -1, activeSlot = 0;
    std::array<int, 32> held {};
    int numHeld = 0, keyVelocity = 100;
    std::array<bool, 128> thruOn {};
    std::atomic<double> lastBpm { 120.0 };
    juce::String currentPreset { "Init" };
    int presetIndex = 0;
    HostPrograms programs;                  // last member: destroyed first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MutatorProcessor)
};
