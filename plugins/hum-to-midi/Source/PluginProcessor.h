// Hum to MIDI - plug-in processor: voice / beatbox in, MIDI out.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_devices/juce_audio_devices.h>
#include "Engine/HumEngine.h"
#include "Params.h"
#include "Presets.h"
#include "PreviewSynth.h"

class HumToMidiProcessor : public juce::AudioProcessor {
public:
    HumToMidiProcessor();
    ~HumToMidiProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // ---- editor interface (message thread)
    int readVis(hm::VisFrame* dest, int max);                 // pulls new display frames
    float inputLevelDb() const { return inLevel.load(); }
    int midiActivity() const { return midiCounter.load(); }

    void armTraining(int cls) { armRequest.store(cls); }
    int armedClass() const { return armRequest.load(); }
    void clearTraining(int cls) { if (cls >= 0 && cls < hm::kNumClasses) clearRequest[(size_t) cls].store(true); }
    int trainingCount(int cls) const { return trainCount[(size_t) juce::jlimit(0, hm::kNumClasses - 1, cls)].load(); }
    int hitCounter(int cls) const { return hitCount[(size_t) juce::jlimit(0, hm::kNumClasses - 1, cls)].load(); }

    void setRecording(bool on);
    bool isRecording() const { return recording.load(); }
    void clearTake();
    int takeNoteCount() const { return takeNotes.load(); }
    double takeBeats() const { return takeLength.load(); }
    juce::File writeTakeToMidiFile();                         // for Drag MIDI; returns {} if empty

    void applyPreset(int index);
    juce::File userPresetFolder() const;
    bool saveUserPreset(const juce::String& name);
    bool loadUserPreset(const juce::File& f);

    juce::String routingHint() const;

private:
    hm::EngineSettings readSettings() const;
    void handleControlRequests();
    void publishTrainingSnapshot(bool force);

    hm::HumEngine engine;
    PreviewSynth synth;
    hm::EventList events;
    std::vector<hm::VisFrame> visScratch;
    std::vector<float> mono;
    double sr = 44100.0;

    // display fifo
    juce::AbstractFifo visFifo { 4096 };
    std::vector<hm::VisFrame> visBuf = std::vector<hm::VisFrame>(4096);
    std::atomic<float> inLevel { -120.f };
    std::atomic<int> midiCounter { 0 };

    // training: audio thread owns the models; the message thread talks to it through these
    std::atomic<int> armRequest { -1 };
    std::array<std::atomic<bool>, hm::kNumClasses> clearRequest {};
    std::array<std::atomic<int>, hm::kNumClasses> trainCount {};
    std::array<std::atomic<int>, hm::kNumClasses> hitCount {};
    juce::SpinLock snapshotLock;
    std::array<std::vector<hm::Features>, hm::kNumClasses> snapshot;        // guarded by snapshotLock
    std::array<std::vector<hm::Features>, hm::kNumClasses> pendingLoad;     // guarded by snapshotLock
    std::atomic<bool> loadPending { false }, snapshotDirty { true };

    // take recording
    juce::SpinLock takeLock;
    hm::MidiCapture take;                                                    // guarded by takeLock
    std::atomic<bool> recording { false }, recordStartRequest { false }, takeAligned { false };
    std::atomic<int> takeNotes { 0 };
    std::atomic<double> takeLength { 0.0 };
    double freeBeat = 0.0, takeStartBeat = -1.0, lastBpm = 120.0;
    bool wasRecording = false;

    std::unique_ptr<juce::MidiOutput> virtualOut;   // standalone on macOS / Linux
    int currentPreset = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HumToMidiProcessor)
};
