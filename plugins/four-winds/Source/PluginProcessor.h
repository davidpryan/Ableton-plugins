// Four Winds: four-line generative note player. Instrument with MIDI output (Live can't host third-party MIDI effects).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <memory>
#include "HostPrograms.h"
#include "Params.h"
#include "Engine/WindsEngine.h"
#include "PreviewSynth.h"

class WindsProcessor : public juce::AudioProcessor {
public:
    WindsProcessor();

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Four Winds"; }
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

    juce::AudioProcessorValueTreeState apvts;

    void setParam(const juce::String& id, float value);
    fw::Settings buildSettings() const;                      // from the parameters; base follows the keys in key modes
    fw::Take currentTake() const;
    void requestRecapture() { recapture.store(true); }
    void newVariation();

    void loadFactory(int index);
    bool saveUser(const juce::File&);
    bool loadUser(const juce::File&);
    static juce::File userFolder();
    juce::String presetName { "Init" };

    juce::File createMidiExportFile() const;

    // audio thread writes, UI reads
    std::atomic<double> playBeat { -1.0 };                   // beats since cycle 0, < 0 when stopped
    std::atomic<int> keyBase { -1 };                         // the note leading a key mode
    std::atomic<double> lastBpm { 120.0 };
    std::array<std::atomic<uint32_t>, fw::kLines> hits {};   // counts note-ons per line

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    float value(const char* id) const { return apvts.getRawParameterValue(id)->load(); }
    std::unique_ptr<juce::XmlElement> stateXml();
    bool applyXml(const juce::XmlElement&);
    void runSegment(int from, int to, double ppq, double bps, bool hostPlaying, juce::MidiBuffer&);
    void emit(int offset, juce::MidiBuffer&);

    std::array<std::array<std::atomic<float>*, ids::kNumLineParams>, fw::kLines> lineRaw {};

    mutable juce::SpinLock takeLock;
    fw::Take take;                       // guarded by takeLock
    fw::Take audioTake;
    std::atomic<bool> recapture { false };

    // audio state
    std::unique_ptr<fw::Scheduler> sched;
    std::unique_ptr<fw::EventList> events;
    PreviewSynth synth;
    double sampleRate = 44100.0, internalPpq = 0.0, expectedPpq = -1.0, origin = 0.0;
    bool wasRunning = false, keysActive = false;
    int held[32] {}, numHeld = 0, latched = -1;

    HostPrograms programs;   // last member: destroyed first
    int factoryIndex = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(WindsProcessor)
};
