// Hat Roller - processor: MIDI hat-roll generator + preview synth, instrument plug-in with MIDI output.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HostPrograms.h"
#include <atomic>
#include <memory>
#include <vector>
#include <array>
#include "Params.h"
#include "Engine/HatEngine.h"
#include "PreviewSynth.h"
#include "Presets.h"

class HatRollerProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    HatRollerProcessor();
    ~HatRollerProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Hat Roller"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram (int i) override { programs.select (i); }
    const juce::String getProgramName (int i) override { return programs.getName (i); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // ---- interface used by the editor ----
    juce::UndoManager undo;                         // must precede apvts
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;

    hat::Settings buildSettings() const;
    juce::File createMidiExportFile() const;

    std::atomic<float> cyclePosition { 0.f };       // 0..1 through current cycle
    std::atomic<int>   activeNote { -1 };
    std::atomic<float> lastHitLevel { 0.f };        // 0..1, decays
    std::atomic<bool>  hostPlaying { false };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void timerCallback() override;                  // message thread: rebuild scheduler on setting changes
    float raw(const char* id) const;
    std::unique_ptr<hat::Scheduler> makeScheduler() const;
    void sendAllOff(juce::MidiBuffer& midi, int sample, int channel, bool midiOut);

    std::vector<std::atomic<float>*> engineParams;  // params that affect the generated cycle
    std::vector<float> lastEngineValues;            // timer thread only

    std::unique_ptr<hat::Scheduler> sched;          // audio thread owns
    std::atomic<hat::Scheduler*> pendingSched { nullptr };
    std::atomic<hat::Scheduler*> retiredSched { nullptr };

    PreviewSynth synth;
    std::vector<hat::ScheduledNote> events;

    // audio-thread state
    double sampleRate = 44100.0;
    double internalPpq = 0.0;
    double expectedPpq = -1.0;
    double cycleOriginPpq = 0.0;
    bool wasPlaying = false;
    bool prevMidiOut = true;
    std::atomic<double> lastBpm { 120.0 };
    int heldNotes[32] {}; int heldVel[32] {}; int numHeld = 0;
    int latchNote = -1, latchVel = 100;
    std::array<int, 128> sounding {};               // note-on counts we have sent
    int soundingChannel = 1;
    int prevHeld = -1;

    // cached param pointers
    std::atomic<float> *pTrigger, *pBase, *pChan, *pRetrig, *pSynthOn, *pSynthVol, *pSynthTone,
                       *pSynthDecay, *pSynthType, *pMidiOut, *pCycle;

    HostPrograms programs;   // last member: destroyed first


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HatRollerProcessor)
};
