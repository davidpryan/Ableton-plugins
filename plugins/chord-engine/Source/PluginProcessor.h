// Chord Engine - processor: chord player / arp / groove / progression MIDI generator + preview synth.
// Built as an instrument with MIDI output (Ableton Live Standard cannot host third-party MIDI effects).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HostPrograms.h"
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include "Params.h"
#include "Engine/ChordEngine.h"
#include "Engine/MapIO.h"
#include "PolySynth.h"
#include "Presets.h"

class ChordEngineProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    ChordEngineProcessor();
    ~ChordEngineProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Chord Engine"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram (int i) override { programs.select (i); }
    const juce::String getProgramName (int i) override { return programs.getName (i); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // ---- interface used by the editor (message thread) ----
    juce::UndoManager undo;                         // must precede apvts
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;
    ce::Engine engine;                              // audio thread only (atomics are readable from the UI)

    ce::Settings buildSettings() const;
    ce::ChordMap getMap() const;                    // current manual chord map (with wrap settings)
    void setMapChord(int key, const std::vector<int>& absoluteNotes);   // notes are stored relative to the key
    void clearMapChord(int key);
    void clearMap();
    void setMapFromString(const juce::String&);
    juce::File createMidiExportFile() const;

    void applyRhythmPreset(int index);
    void randomizeGroove(float complexity);
    void randomizeArp();
    void regenerateProgression(bool newSeed);
    int reharmonizeProgression(float amount);       // returns the number of chords changed
    void setProgSlot(int slot, int rootOffset, int type, int beats);
    void auditionNote(int note, bool on);           // routed through the engine like incoming MIDI
    float rawParam(const char* id) const { return apvts.getRawParameterValue(id)->load(); }
    void setParam(const juce::String& id, float realValue);
    int  getInt(const char* id) const { return juce::roundToInt(rawParam(id)); }

    std::atomic<bool>   hostPlaying { false };
    std::atomic<double> lastBpm { 120.0 };
    std::atomic<float>  outLevel { 0.f };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void timerCallback() override;
    void refreshMapFromState();

    struct Ptrs {
        std::atomic<float> *source, *style, *keyRoot, *scale, *chordKind, *chordOct, *inversion, *spread, *octave, *bass, *voiceLead,
            *fixedVel, *velFixed, *humVel, *humTime, *strumMs, *strumDir, *strumCurve, *trigLow, *trigHigh, *passThru, *scaleLock, *hold,
            *ksOn, *ksBase, *arpPattern, *arpRate, *arpFeel, *arpOctaves, *arpLen, *arpGate, *arpSwing, *arpHum, *arpRetrig,
            *gvRate, *gvFeel, *gvLen, *gvGate, *gvSwing, *progMode, *progLen, *audition, *seed, *outChannel, *midiOut,
            *synthOn, *synthVol, *synthWave, *synthCutoff, *synthAttack, *synthRelease, *mapWrap, *mapWrapBase, *voiceMode;
        std::array<std::atomic<float>*, ce::kSteps> aOn, aOct, aIdx, aVel, aGate, gOn, gVel, gLen;
        std::array<std::atomic<float>*, ce::kMaxProgSlots> pRoot, pType, pBeats, pInv, pLock;
    } p {};

    PolySynth synth;
    ce::ChordMap audioMap;                          // audio-thread copy
    ce::ChordMap pendingMap;                        // guarded by mapLock
    juce::SpinLock mapLock;
    std::atomic<int> mapVersion { 0 };
    int audioMapVersion = -1;
    int audioWrapSeen = -1, audioWrapBaseSeen = -1;
    juce::String lastMapString;

    juce::AbstractFifo auditionFifo { 64 };
    std::array<std::pair<int, bool>, 64> auditionBuf {};

    std::vector<ce::InEvent> inEvents;
    std::vector<ce::OutEvent> outEvents;
    juce::MidiBuffer scratch;
    double sampleRate = 44100.0;
    int soundingChannel = 1;
    bool prevMidiOut = true;
    std::array<int, 128> sentOn {};

    HostPrograms programs;   // last member: destroyed first


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ChordEngineProcessor)
};
