// Drum Lanes: MIDI drum step sequencer, built as an instrument with MIDI output and a preview kit.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine/LaneEngine.h"
#include "HostPrograms.h"
#include "PreviewKit.h"
#include <atomic>
#include <functional>
#include <vector>

class DrumLanesProcessor : public juce::AudioProcessor, private juce::Timer {
public:
    DrumLanesProcessor();
    ~DrumLanesProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Drum Lanes"; }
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

    dl::Bank bank() const;
    void edit(const std::function<void(dl::Bank&)>& change, bool undoable = true);
    void pushUndo();                       // call once before a drag made of many edit()s
    void undo();
    void redo();
    int revision() const { return version.load(); }

    void loadFactoryPreset(int index);
    bool loadUserPreset(const juce::File&);
    bool saveUserPreset(const juce::String& name);
    juce::String presetName() const;
    int factoryIndex() const { return currentFactory.load(); }

    int editPattern() const;               // the pattern the Pattern parameter points at
    void selectPattern(int index);
    dl::Settings settings() const;
    juce::File createMidiExportFile() const;

    std::atomic<double> playPosition { -1.0 };   // quarter notes, negative when stopped
    std::atomic<int> playingPattern { 0 };
    std::atomic<int> flash[dl::kLanes] {};        // hit counters for the lane lamps

private:
    void timerCallback() override;
    void publish(const dl::Bank&);
    void setParam(const juce::String& id, float realValue);
    float value(const std::atomic<float>* p) const { return p->load(); }

    struct Pending { double off = 0; int note = -1; int channel = 1; };
    void flushNotes(juce::MidiBuffer&, int sample);

    // bank shared between threads
    mutable juce::SpinLock bankLock;
    dl::Bank shared;
    std::atomic<int> version { 1 };
    std::vector<dl::Bank> undoStack, redoStack;   // message thread only

    // audio thread
    dl::Bank audioBank;
    int audioVersion = 0;
    double sr = 44100.0, freePosition = 0.0, lastEnd = -1.0;
    int activePattern = 0;
    bool running = false;
    std::array<Pending, 64> pending {};
    std::vector<dl::Hit> hits;
    PreviewKit kit;
    std::atomic<int> keyPattern { -1 };
    std::atomic<double> lastBpm { 120.0 };

    std::atomic<float> *pPattern, *pSwitch, *pSync, *pShuffle, *pGate, *pChance, *pVelocity, *pChannel,
                       *pMidiOut, *pKeys, *pSynth, *pVolume, *pBars;
    std::atomic<float> *pMute[dl::kLanes], *pSolo[dl::kLanes];

    std::atomic<int> currentFactory { 0 };
    juce::String userName;                        // guarded by bankLock
    HostPrograms programs;                        // last member: destroyed first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DrumLanesProcessor)
};
