// Groove Lab - processor: humanizer + generative 2-step / probability drum sequencer.
// Built as an instrument with MIDI output (Ableton Live cannot host third-party MIDI effects).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HostPrograms.h"
#include <array>
#include <atomic>
#include <vector>
#include "Params.h"
#include "Engine/GrooveEngine.h"
#include "DrumSynth.h"
#include "Presets.h"

class GrooveLabProcessor : public juce::AudioProcessor, private juce::ValueTree::Listener, private juce::Timer {
public:
    GrooveLabProcessor();
    ~GrooveLabProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Groove Lab"; }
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

    // ---- interface used by the editor (message thread) ----
    juce::UndoManager undo;                         // must precede apvts
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;

    gl::Bank getBank() const;
    void commitBank(const gl::Bank&);               // undoable; writes the state property
    int  currentSlot() const;
    void actionGenerate(int slot, bool reseed);     // style templates -> pattern (unlocked lanes only)
    void actionApplyGenreSetup();                   // beat school: swing, steps, lane push/pull for the chosen genre, then generate
    void actionMutate(int slot);
    void actionClear(int slot);
    void actionRandomizeLane(int slot, int lane);
    void actionCopy(int from, int to);
    void actionSwap();
    void regenerateBoth();                          // A with the seed, B with a related seed (for morphing)
    void rebaselineLive();

    gl::GenOptions buildGenOptions() const;
    gl::SeqSettings buildSeqSettings() const;
    gl::HumSettings buildHumSettings(bool generated) const;
    juce::File createMidiExportFile() const;

    std::atomic<int>   bankVersion { 0 };
    std::atomic<long long> gridStep { -1 };         // global step counter of the generator (UI playhead), -1 = idle
    std::array<std::atomic<float>, gl::kLanes> laneHit {};
    std::atomic<bool>  hostPlaying { false };
    std::atomic<double> lastBpm { 120.0 };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String laneId(int lane, const char* suffix) { return "l" + juce::String(lane) + suffix; }

private:
    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
    void timerCallback() override;
    float raw(const juce::String& id) const;
    void applyBankString(const juce::String&);
    void ensureDefaultBank();

    // pattern bank shared with the audio thread
    mutable juce::SpinLock bankLock;
    gl::Bank bank;
    gl::Bank audioBank;
    int audioBankVersion = -1;
    std::vector<float> liveSnapshot;
    std::vector<float> liveSnapshotNow() const;

    // ---- audio-thread state ----
    struct QEvt { long long time; uint8_t on, note, vel, ch, voice; };
    static constexpr int kQueue = 4096;
    std::array<QEvt, kQueue> queue {};
    std::array<QEvt, kQueue> due {};
    int queueCount = 0;
    void push(long long t, bool on, int note, int vel, int ch, int voice);
    void flushQueue(long long now);

    DrumSynth synth;
    std::vector<gl::NoteEvt> events;
    std::array<std::array<uint8_t, 128>, 16> sounding {};
    std::array<long long, 128> inputDelay {};
    std::array<int, 128> inputVoice {};
    double sampleRate = 44100.0;
    long long now = 0;
    double genCursor = 0.0, expectedPos = -1.0, auditionPpq = 0.0, freePpq = 0.0;
    bool wasGen = false;
    int lastMode = -1;
    uint32_t inputCounter = 0;
    std::vector<juce::MidiMessage> passThrough;

    juce::MidiBuffer scratchIn;

    struct LanePtrs { std::atomic<float> *mute, *solo, *lock, *note, *len, *rot, *shift, *lvl, *dec, *chain, *chainP; };
    struct Ptrs {
        std::atomic<float> *mode, *style, *density, *variation, *swing, *hSwing, *morph, *steps, *seed, *rate, *swingGrid,
            *genProb, *reroll, *slot, *audition, *live, *randMode, *outChannel, *midiOut, *exportBars, *synthOn, *synthVol,
            *kit, *hGrid, *hQuant, *hSpread, *hVelSpread, *hVelGroove, *hGhost, *hGhostVel, *hGhostPos, *hLatency, *humGen, *genre, *lesson;
        std::array<LanePtrs, gl::kLanes> lane;
    } P {};
    bool prevMidiOut = true;

    HostPrograms programs;   // last member: destroyed first


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GrooveLabProcessor)
};
