// Drum Terrain: map-based drum generator, built as an instrument with MIDI output and a preview kit.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine/TerrainEngine.h"
#include "HostPrograms.h"
#include "PreviewKit.h"
#include <atomic>
#include <vector>

class DrumTerrainProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    DrumTerrainProcessor();
    ~DrumTerrainProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Drum Terrain"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram(int i) override { programs.select(i); }
    const juce::String getProgramName(int i) override { return programs.getName(i); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // ---- editor interface (message thread) ----
    juce::AudioProcessorValueTreeState apvts;

    dt::Settings settings() const;              // current parameter values (safe on any thread)
    float param(const juce::String& id) const;
    void setParam(const juce::String& id, float realValue);

    void pushUndo();
    void undo();
    void redo();

    void loadFactoryPreset(int index);
    bool loadUserPreset(const juce::File&);
    bool saveUserPreset(const juce::String& name);
    juce::String presetName() const;
    int factoryIndex() const { return currentFactory.load(); }

    void spawnPosition();
    void randomDensity();
    void reseed();
    void setLock(int part, bool shouldLock);
    void audition(int output) { auditionBits.fetch_or(1u << output); }
    void learn(int output) { learnedNote = -1; learnOutput = output; }   // -1 leaves learn mode
    int learning() const { return learnOutput.load(); }
    juce::File createMidiExportFile() const;

    std::atomic<double> playPosition { -1.0 };   // quarter notes, negative when stopped
    std::atomic<long long> resetTick { 0 };
    std::atomic<int> flash[dt::kOutputs] {};     // hit counters for the lamps

private:
    void timerCallback() override;
    juce::ValueTree snapshot() const;
    void restore(const juce::ValueTree&);

    struct Pending { double off = 0; int note = -1; int channel = 1; };
    void flushNotes(juce::MidiBuffer&, int sample);
    void noteOn(juce::MidiBuffer&, int note, int velocity, int channel, int sample, double off);

    std::vector<juce::ValueTree> undoStack, redoStack;   // message thread only

    // audio thread
    double sr = 44100.0, freePosition = 0.0, lastEnd = -1.0, idleClock = 0.0;
    bool running = false;
    std::array<Pending, 64> pending {};
    std::vector<dt::Hit> hits;
    PreviewKit kit;
    std::atomic<double> lastBpm { 120.0 };
    std::atomic<unsigned> auditionBits { 0 };
    std::atomic<int> learnOutput { -1 }, learnedNote { -1 };

    struct PartRaw { std::atomic<float> *density, *accent, *random, *echo, *mute, *lock, *lockX, *lockY; };
    std::array<PartRaw, dt::kParts> pParts {};
    std::array<std::atomic<float>*, dt::kOutputs> pNotes {};
    std::atomic<float> *pMap, *pX, *pY, *pRate, *pLength, *pSwing, *pGate, *pSeed, *pOn, *pSync, *pChannel,
                       *pMidiOut, *pSynth, *pVolume, *pBars, *pResetKey;

    std::atomic<int> currentFactory { 0 };
    mutable juce::SpinLock nameLock;
    juce::String userName;
    HostPrograms programs;                        // last member: destroyed first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrumTerrainProcessor)
};
