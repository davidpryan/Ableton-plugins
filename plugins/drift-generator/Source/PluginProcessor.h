// Drift Generator - processor: generative ambient MIDI (four drifting loops), instrument plug-in with MIDI output.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HostPrograms.h"
#include <array>
#include <atomic>
#include <memory>
#include "Params.h"
#include "Engine/DriftEngine.h"
#include "PreviewSynth.h"
#include "Presets.h"

class DriftProcessor : public juce::AudioProcessor {
public:
    DriftProcessor();
    ~DriftProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Drift Generator"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram (int i) override { programs.select (i); }
    const juce::String getProgramName (int i) override { return programs.getName (i); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // ---------------- interface used by the editor / presets ----------------
    juce::UndoManager undo;                         // parameter undo; must precede apvts
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;

    // Settings from the current parameter values (cached atomics, no allocation: safe on any thread).
    dg::Settings buildSettings() const;
    juce::File createMidiExportFile() const;        // .mid in the temp dir for Drag MIDI
    void rerollSeed();                              // new random seed (undoable)
    void reseedLoop(int loop);                      // only that loop gets a fresh phrase (shifts its phase + drift)

    // Live feedback for the UI (audio thread writes, UI reads)
    std::atomic<bool>   hostPlaying { false };
    std::atomic<bool>   running { false };          // true while notes are being generated
    std::atomic<int>    transposeLive { 0 };
    std::atomic<double> playBeat { 0.0 };
    std::array<std::atomic<int>, dg::kNumLoops> loopPos {};       // current phrase step per loop (-1 idle)
    std::array<std::atomic<int>, dg::kNumLoops> loopHitStep {};   // phrase step of the latest note-on
    std::array<std::atomic<int>, dg::kNumLoops> loopHitTick {};   // increments on every note-on

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    std::array<std::array<std::atomic<float>*, ids::kNumKeys>, dg::kNumLoops> lp {};
    std::atomic<float> *pScale, *pRoot, *pChance, *pTranspose, *pSeed, *pHumVel, *pHumTime, *pTrigger, *pFollow, *pBase,
                       *pMidiOut, *pExportBars, *pSynthOn, *pSynthVol, *pSynthWave, *pSynthAttack, *pSynthRelease,
                       *pSynthCutoff, *pSynthSpace;

    // audio-thread state
    dg::Scheduler sched;
    std::unique_ptr<dg::EventList> events;
    PreviewSynth synth;
    double sampleRate = 44100.0;
    double internalPpq = 0.0, expectedPpq = -1.0;
    bool wasPlaying = false, prevMidiOut = true, wasRunning = false;
    std::atomic<double> lastBpm { 120.0 };
    int heldNotes[32] {}; int numHeld = 0;
    int latchNote = -1;
    int lastMode = -1;

    HostPrograms programs;   // last member: destroyed first


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DriftProcessor)
};
