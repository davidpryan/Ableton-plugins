// Kit Stepper: a ten-channel drum machine with its own pattern sequencer. An instrument with MIDI output.
#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <vector>
#include "Engine/Sampler.h"
#include "Engine/Sequencer.h"
#include "HostPrograms.h"
#include "Params.h"
#include "Presets.h"

class KitStepperProcessor : public juce::AudioProcessor,
                            private juce::ValueTree::Listener,
                            private juce::Timer
{
public:
    KitStepperProcessor();
    ~KitStepperProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Kit Stepper"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram(int i) override { programs.select(i); }
    const juce::String getProgramName(int i) override { return programs.getName(i); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // ---- message thread ----
    juce::UndoManager undo;   // must precede apvts
    juce::AudioProcessorValueTreeState apvts;

    ks::Bank getBank() const;
    void commitBank(const ks::Bank&, const juce::String& actionName); // undoable
    int selectedPattern() const;
    float param(const juce::String& id) const;                       // real value
    void setParam(const juce::String& id, float realValue);

    void loadFactory(int index);
    int factoryIndex() const { return presetIndex; }
    juce::String presetName() const { return apvts.state.getProperty("presetName", "Four on the Floor").toString(); }
    bool savePreset(const juce::File&);
    bool loadPreset(const juce::File&);

    bool loadSample(int channel, const juce::File&);   // false if the file can't be read
    void clearSample(int channel);
    void chooseBuiltIn(int channel, int index);
    juce::String channelName(int channel) const;
    bool sampleMissing(int channel) const;
    juce::String samplePath(int channel) const { return apvts.state.getProperty(ids::sampleProp(channel)).toString(); }
    juce::String wildcard() const { return formats.getWildcardForAllFormats(); }

    void audition(int channel) { auditionBits.fetch_or(1u << channel); }
    juce::File createMidiFile() const;

    // ---- for the editor, written by the audio thread ----
    std::atomic<int> bankVersion { 0 };
    std::atomic<int> playStep { -1 }, playPattern { 0 };
    std::array<std::atomic<int>, ks::kChannels> hitCount {};

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
    void valueTreeRedirected(juce::ValueTree&) override { reloadFromState(); }
    void timerCallback() override;
    void reloadFromState();
    void reloadSample(int channel);

    struct ChannelParams
    {
        std::atomic<float>*sound, *level, *pan, *pitch, *length, *vel, *tone, *start, *gate, *choke, *mute, *solo, *note;
    };
    std::array<ChannelParams, ks::kChannels> cp {};
    std::atomic<float>*pPattern {}, *pSwing {}, *pFlam {}, *pSeqOn {}, *pRun {}, *pMidiOut {}, *pMidiCh {}, *pMaster {};

    static BusesProperties buses();
    ks::ChannelSettings settingsFor(int channel) const;
    void startHit(int channel, float velocity01, int gateSamples);
    void sendNoteOff(juce::MidiBuffer&, int channel, int offset);

    // built-ins live for as long as any instance does, so the audio thread can hold plain pointers to them
    std::array<ks::SamplePtr, ks::kNumBuiltIns> builtIns;

    // user samples: written by the message thread, picked up by the audio thread
    juce::AudioFormatManager formats;
    mutable juce::SpinLock sampleLock;
    std::array<ks::SamplePtr, ks::kChannels> userSamples, audioSamples;
    std::array<juce::String, ks::kChannels> loadedPath;
    std::vector<ks::SamplePtr> retired;       // freed on the message thread once the audio thread lets go
    std::atomic<int> sampleVersion { 0 };
    int audioSampleVersion = -1;

    mutable juce::SpinLock bankLock;
    ks::Bank bank {}, audioBank {};
    int audioBankVersion = -1;

    // ---- audio thread ----
    ks::Sequencer sequencer;
    std::array<ks::Channel, ks::kChannels> channels;
    std::array<ks::Hit, ks::Sequencer::kMaxHits> hits {};
    struct Trigger { int offset, channel, velocity, gate; bool noteOff, fromSequencer; };
    static constexpr int kMaxTriggers = 2048;
    std::array<Trigger, kMaxTriggers> triggers {};
    std::array<int, ks::kChannels> sentNote {}, sentChannel {};
    std::array<long long, ks::kChannels> noteOffAt {};
    long long clock = 0;
    double freeQuarters = 0.0, sampleRate = 44100.0;
    float masterGain = 0.0f;
    std::atomic<unsigned> auditionBits { 0 };

    int presetIndex = 0;
    HostPrograms programs; // last member: destroyed first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(KitStepperProcessor)
};
