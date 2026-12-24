// Progression Pad: chord pads and a progression timeline. An instrument with MIDI output (Live can't host
// third-party MIDI effects).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <deque>
#include <functional>
#include <memory>
#include "HostPrograms.h"
#include "Params.h"
#include "Engine/Player.h"
#include "PreviewSynth.h"

class ProgressionProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    ProgressionProcessor();
    ~ProgressionProcessor() override { stopTimer(); }

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Progression Pad"; }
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

    juce::AudioProcessorValueTreeState apvts;

    // ---- pattern data (message thread) ----
    const pp::Bank& data() const { return bank; }
    const pp::Pattern& pattern() const { return bank[(size_t) currentPattern()]; }
    int currentPattern() const { return juce::jlimit(0, pp::kPatterns - 1, juce::roundToInt(value(ids::pattern))); }
    int selectedPad() const { return juce::jlimit(0, pp::kPads - 1, juce::roundToInt(value(ids::chord)) - 1); }
    float value(const char* id) const { return apvts.getRawParameterValue(id)->load(); }
    void setParam(const char* id, float value);
    void beginEdit();                                        // snapshot for undo
    void edit(const std::function<void(pp::Pattern&)>&);     // changes the selected pattern
    void editBank(const std::function<void(pp::Bank&)>&);
    void undo();
    void redo();
    void copyChord() { clipboard = pattern().pads[(size_t) selectedPad()]; }
    void pasteChord();

    // ---- playing by hand (from the editor) ----
    void padDown(int pad);                                   // selects and sounds
    void padUp();

    // ---- presets ----
    void loadFactory(int index);
    bool saveUser(const juce::File&);
    bool loadUser(const juce::File&);
    static juce::File userFolder();
    juce::String presetName { "Init" };
    juce::File createMidiExportFile() const;                 // selected pattern's timeline, for drag and drop

    pp::Globals buildGlobals() const;
    void collect();                                          // applies recorded and learned chords (timer)

    // editor <-> audio
    std::atomic<bool> recording { false }, learning { false };
    std::atomic<int> playSeqPad { -1 }, playLivePad { -1 }, playPattern { -1 }, dataVersion { 1 };
    std::atomic<double> playPos { -1.0 };
    std::array<std::atomic<uint64_t>, 2> soundingNotes {};   // one bit per MIDI note

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void timerCallback() override { collect(); }
    std::unique_ptr<juce::XmlElement> stateXml();
    bool applyXml(const juce::XmlElement&);
    void replaceBank(const pp::Bank&);

    juce::SpinLock lock;
    pp::Bank bank, audioBank;
    int audioVersion = 0;
    std::deque<std::unique_ptr<pp::Bank>> undoStack, redoStack;
    pp::Chord clipboard;

    // editor -> audio: pad presses (pad, or -1 for release)
    juce::AbstractFifo commandFifo { 64 };
    std::array<int, 64> commands {};
    void pushCommand(int);
    // audio -> editor: recorded chords and learned chords
    struct Capture { int type, pattern, pad, start, len, n; std::array<int, pp::kMaxNotes> note, vel; };
    juce::AbstractFifo captureFifo { 32 };
    std::array<Capture, 32> captures {};
    void pushCapture(const Capture&);

    // audio state
    pp::Player player;
    std::unique_ptr<pp::EventList> events;
    PreviewSynth synth;
    juce::MidiBuffer outMidi;
    double sampleRate = 44100.0, internalPpq = 0.0, expectedPpq = -1.0;
    bool wasRunning = false, wasHostClock = false, lastTrig = false;
    int liveKey = -1, lastChordParam = 0;
    double recFrom = -1.0;
    int recPad = 0, recPattern = 0;
    std::array<bool, 128> learnHeld {};
    Capture learned {};

    HostPrograms programs;   // last member: destroyed first
    int factoryIndex = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ProgressionProcessor)
};
