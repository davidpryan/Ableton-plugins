// Riff and Step - processor: riff generator + multi-lane step sequencer, instrument plug-in with MIDI output.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HostPrograms.h"
#include <atomic>
#include <array>
#include <memory>
#include <vector>
#include "Params.h"
#include "Engine/RiffEngine.h"
#include "PreviewSynth.h"
#include "Presets.h"

class RiffStepProcessor : public juce::AudioProcessor {
public:
    RiffStepProcessor();
    ~RiffStepProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Riff and Step"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram (int i) override { programs.select (i); }
    const juce::String getProgramName (int i) override { return programs.getName (i); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // ---------------- interface used by the editor / presets (message thread unless noted) ----------------
    juce::UndoManager undo;                         // parameter undo; must precede apvts
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;

    // Pattern store. The pattern lives outside the parameter tree (too many values to automate).
    rs::Pattern getPattern() const;                 // copy (thread-safe)
    void setPattern(const rs::Pattern&, bool addUndo = true);   // publishes to the audio thread, bumps patternVersion
    bool undoPattern();                             // pattern-level undo/redo (up to 100 steps)
    bool redoPattern();
    bool canUndoPattern() const;
    bool canRedoPattern() const;
    std::atomic<int> patternVersion { 0 };          // UI polls this to repaint

    rs::Settings buildSettings() const;             // from current parameter values (transpose = manual param only)
    rs::RiffSettings buildRiffSettings() const;     // seed field left at 1; callers set a fresh seed per roll
    // Re-rolls (use buildRiffSettings with a fresh random seed internally). All respect locks and push undo.
    void rollAll();                                 // generateRiff
    void rollLane(int lane);                        // randomizeLane
    void evolve(float amount);                      // evolveRiff
    void applyEuclidFromParams();                   // applyEuclid(euclidPulses, euclidRot)
    void applyScaleChange(int oldScale, int newScale); // optional re-quantize helper, no-op for degree lanes
    juce::File createMidiExportFile() const;        // .mid in temp dir for Drag MIDI

    // Live feedback for the UI (audio thread writes, UI reads)
    std::atomic<double> playBeat { 0.0 };           // absolute beat position currently being rendered
    std::atomic<bool>   hostPlaying { false };
    std::atomic<bool>   sequencerActive { false };  // true while notes are being generated
    std::atomic<int>    transposeLive { 0 };        // semitones applied from MIDI input
    std::atomic<int>    lastNoteOnStep { -1 };      // trig-lane step of the most recent note-on
    std::atomic<int>    lastNoteOnTick { 0 };       // increments on every note-on (UI flash)
    std::array<std::atomic<int>, rs::NumLanes> lanePlayPos {}; // current step index per lane (UI playhead)
    std::atomic<float>  lastHitLevel { 0.f };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    float raw(const char* id) const;
    void sendAllOff(juce::MidiBuffer& midi, int sample, int channel, bool send);
    void pushUndoSnapshot();

    // pattern store (lock only held briefly; audio thread uses try-lock)
    mutable juce::SpinLock patternLock;
    rs::Pattern pattern;
    std::vector<rs::Pattern> undoStack, redoStack;  // message thread only

    // audio-thread state
    rs::Scheduler sched;
    rs::Pattern audioPattern;
    int audioPatternVersion = -1;
    PreviewSynth synth;
    std::vector<rs::ScheduledEvent> events;
    double sampleRate = 44100.0;
    double internalPpq = 0.0;
    double expectedPpq = -1.0;
    double restartOriginPpq = 0.0;
    bool wasPlaying = false;
    bool prevMidiOut = true;
    std::atomic<double> lastBpm { 120.0 };
    int heldNotes[32] {}; int heldVel[32] {}; int numHeld = 0;
    int latchNote = -1;
    int prevHeldTop = -1;
    std::array<int, 128> sounding {};
    int soundingChannel = 1;
    bool prevActive = false;

    std::atomic<float> *pTrigger, *pFollow, *pBase, *pRestart, *pChan, *pMidiOut, *pSynthOn, *pSynthVol,
                       *pSynthWave, *pSynthCutoff, *pSynthRes, *pSynthEnv, *pSynthDecay, *pSynthGlide;

    HostPrograms programs;   // last member: destroyed first


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(RiffStepProcessor)
};
