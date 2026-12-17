// Song Coach - processor: key detection, chord coaching, and a four-part song generator (chords, melody,
// bass, drums) that plays in time with the host and exports MIDI. Built as an instrument with MIDI output
// (Ableton Live Standard cannot host third-party MIDI effects).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HostPrograms.h"
#include <array>
#include <atomic>
#include <memory>
#include <vector>
#include "DrumSynth.h"
#include "Engine/Coach.h"
#include "Engine/Song.h"
#include "Params.h"
#include "PolySynth.h"
#include "Presets.h"

class SongCoachProcessor : public juce::AudioProcessor, public juce::VST3ClientExtensions, private juce::Timer {
public:
    SongCoachProcessor();
    ~SongCoachProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return this; }
    bool getPluginHasMainInput() const override { return false; }      // the audio input is a sidechain (Live: "Audio From")
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Song Coach"; }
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

    struct Rendered {
        std::vector<sc::Note> notes;                // sorted by start, in loop beats
        double loopBeats = 0;
        sc::SongSettings settings;
        struct Sec { int index; double start, len; int kind; };
        std::vector<Sec> secs;                      // sections inside the loop
        int loopSel = 0;
    };
    std::shared_ptr<const Rendered> getRendered() const;
    sc::SongSettings buildSettings() const;
    juce::File createMidiExportFile(unsigned partMask, bool wholeSong) const;

    float rawParam(const char* id) const { return apvts.getRawParameterValue(id)->load(); }
    float rawParam(const juce::String& id) const { return apvts.getRawParameterValue(id)->load(); }
    int   getInt(const char* id) const { return juce::roundToInt(rawParam(id)); }
    int   getInt(const juce::String& id) const { return juce::roundToInt(rawParam(id)); }
    void  setParam(const juce::String& id, float realValue);

    void regenerateProgression(int prog, bool newSeed);
    void rerollPart(int part);
    void setProgSlot(int prog, int slot, int rootOffset, int type, int beats);
    void appendChord(int prog, int rootOffset, int type);
    void auditionChord(const std::vector<int>& notes, bool on);     // routed to the chord preview and MIDI out

    // key detection
    sc::KeyGuess getDetectedKey() const;
    void resetKeyDetection() { resetKeyRequest.store(true); }
    bool analyseMidiFile(const juce::File&);
    void applyKeyGuess(const sc::KeyGuess&);
    std::vector<int> heldNotes() const;

    std::atomic<double> playBeat { 0.0 };           // position inside the loop (beats)
    std::atomic<bool>   transportRunning { false };
    std::atomic<double> lastBpm { 100.0 };
    std::atomic<float>  outLevel { 0.f };
    std::atomic<float>  audioInLevel { 0.f };          // level of the key-detection audio input (0 when nothing is connected)
    std::atomic<uint64_t> heldLo { 0 }, heldHi { 0 };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    struct Ev { int sample; int part; int note; int vel; bool on; };
    struct Direct { int sample, note, vel; bool on; };
    static constexpr size_t kMaxEvs = 8192, kMaxDirect = 1024;
    void timerCallback() override;
    void rebuildIfNeeded(bool force);
    uint64_t paramHash() const;
    void emitWindow(double w0, double w1, int sampleBase, double spb, int numSamples);
    void flushActive(int sample);
    void pushEv(int sample, int part, int note, int vel, bool on, int numSamples);

    PolySynth synthChords, synthMelody, synthBass;
    DrumSynth synthDrums;
    double sampleRate = 44100.0;

    // rendering hand-over (message thread -> audio thread)
    mutable juce::SpinLock renderLock;
    std::shared_ptr<const Rendered> pendingRender, audioRender;
    std::atomic<int> renderVersion { 0 };
    int audioVersion = -1;
    std::vector<juce::RangedAudioParameter*> allParams;
    std::vector<std::atomic<float>*> allRaw;
    uint64_t lastHash = 0;

    // audio thread transport state
    bool wasPlaying = false;
    double expectedPpq = 0.0, internalBeat = 0.0;
    std::array<std::array<int, 128>, 4> active {};
    std::vector<Ev> evs, directEvs, allEvs;          // preallocated: never grow on the audio thread
    std::vector<Direct> direct;
    std::vector<std::atomic<float>*> hashRaw;       // parameters that change the rendered song
    bool prevToMidi = true;
    juce::MidiBuffer outMidi;
    std::array<std::vector<int>, 128> performNotes;
    bool prevPerform = false;

    // UI -> audio audition fifo
    juce::AbstractFifo auditionFifo { 128 };
    struct Aud { int note; bool on; };
    std::array<Aud, 128> auditionBuf {};

    // key tracking
    sc::KeyTracker tracker;
    sc::ChromaAnalyzer chroma;
    std::vector<float> monoScratch;
    std::array<std::atomic<float>, 12> histPublished {};
    std::array<std::atomic<float>, 12> histPending {};
    std::atomic<bool> histPendingFlag { false }, resetKeyRequest { false };
    std::atomic<int> followTicks { 0 };
    int lastFollowRoot = -1; bool lastFollowMinor = false; int timerTicks = 0;

    HostPrograms programs;   // last member: destroyed first


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SongCoachProcessor)
};
