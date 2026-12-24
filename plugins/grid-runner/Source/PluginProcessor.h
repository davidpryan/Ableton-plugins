// Grid Runner: monophonic pattern sequencer. Instrument with MIDI output (Live can't host third-party MIDI effects).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <deque>
#include <functional>
#include <memory>
#include "HostPrograms.h"
#include "Params.h"
#include "Engine/GridEngine.h"
#include "PreviewSynth.h"

class GridProcessor : public juce::AudioProcessor {
public:
    GridProcessor();

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Grid Runner"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram(int i) override { programs.select(i); }
    const juce::String getProgramName(int i) override { return programs.getName(i); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // ---- pattern data (message thread) ----
    const gr::Bank& data() const { return bank; }
    int currentPattern() const;
    void setParam(const char* id, float value);
    void beginEdit();                                        // snapshot for undo
    void edit(const std::function<void(gr::Pattern&)>&);     // changes the selected pattern
    void undo();
    void redo();
    bool copyPattern();
    void pastePattern();

    // ---- presets ----
    void loadFactory(int index);
    bool saveUser(const juce::File&);
    bool loadUser(const juce::File&);
    static juce::File userFolder();
    juce::String presetName { "Init" };

    juce::File createMidiExportFile() const;                 // selected pattern, for drag and drop
    gr::Settings buildSettings() const;

    // audio thread writes, UI reads
    std::atomic<int> playStep { -1 }, playPattern { -1 };
    std::atomic<double> lastBpm { 120.0 };
    std::atomic<int> dataVersion { 1 };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    float value(const char* id) const { return apvts.getRawParameterValue(id)->load(); }
    std::unique_ptr<juce::XmlElement> stateXml();
    bool applyXml(const juce::XmlElement&);
    void replaceBank(const gr::Bank&);

    juce::SpinLock lock;
    gr::Bank bank, audioBank;
    int audioVersion = 0;
    std::deque<std::unique_ptr<gr::Bank>> undoStack, redoStack;
    std::unique_ptr<gr::Pattern> clipboard;

    // audio state
    gr::Scheduler sched;
    std::unique_ptr<gr::EventList> events;
    PreviewSynth synth;
    double sampleRate = 44100.0, internalPpq = 0.0, expectedPpq = -1.0;
    bool wasRunning = false, wasHostClock = false;
    int held[32] {}, numHeld = 0, latched = -1;
    float curveNow = 0.f;

    HostPrograms programs;   // last member: destroyed first
    int factoryIndex = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(GridProcessor)
};
