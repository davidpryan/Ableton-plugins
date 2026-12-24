// Low Walker - bassline generator. An instrument with MIDI output (Live can't host third-party MIDI effects).
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include "Engine/WalkerEngine.h"
#include "HostPrograms.h"
#include "Params.h"
#include "PreviewSynth.h"

class LowWalkerProcessor : public juce::AudioProcessor {
public:
    LowWalkerProcessor();

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Low Walker"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram (int i) override { programs.select (i); }
    const juce::String getProgramName (int i) override { return programs.getName (i); }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- used by the editor (message thread) ----
    juce::AudioProcessorValueTreeState apvts;

    int currentSlot() const;
    lw::Settings settingsFor (int slot) const;          // safe on any thread
    void applySettings (int slot, const lw::Settings&); // writes the slot's parameters
    lw::Edits editsFor (int slot) const;
    void setEdits (int slot, const lw::Edits&);
    lw::Performance livePerformance (const lw::Settings&) const;

    void loadPreset (int index);
    void randomise (int slot);
    void clearPattern (int slot);       // parameters back to default, hand edits gone
    void copyPattern (int from, int to);
    juce::File createMidiExportFile() const;

    std::atomic<bool> audition { false };       // the Run button
    std::atomic<bool> running { false };
    std::atomic<int> playStep { -1 };           // step position inside the loop, -1 when stopped
    std::atomic<int> liveRoot { -1 };           // root coming from played notes
    std::atomic<bool> liveMinor { false };
    std::atomic<float> liveVelocity { 1.f };
    std::atomic<int> currentPreset { 0 };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void setParam (const juce::String& id, float value);
    void flushOffs (juce::MidiBuffer&, double upToBeat, double blockStart, double samplesPerBeat, int numSamples, int channel, bool send);
    void allOff (juce::MidiBuffer&, int channel, bool send);

    std::array<std::array<std::atomic<float>*, ids::numPerSlot>, lw::kNumSlots> slotParams {};
    std::atomic<float> *pSlot, *pMode, *pFollowPitch, *pFollowVel, *pMatchChord, *pFollowOct, *pOctave,
                       *pVelAdj, *pLenAdj, *pChan, *pMidiOut, *pSynthOn, *pSynthVol, *pSynthTone;

    mutable juce::SpinLock editLock;
    std::array<lw::Edits, lw::kNumSlots> edits;
    std::atomic<int> editVersion { 0 };

    // audio thread
    lw::Edits audioEdits;
    int audioEditSlot = -1, audioEditVersion = -1;
    struct Pending { double off = 0; int note = -1; };
    std::array<Pending, 16> pending {};
    std::array<bool, 128> passing {};       // notes passed straight through
    std::array<int, 128> heldVelocity {};
    double sampleRate = 44100.0, freeBeat = 0.0, keyOrigin = 0.0, expectedBeat = -1.0;
    bool wasRunning = false, wasHostClock = false;
    int soundingChannel = 1, outputSample = 0;
    PreviewSynth synth;
    std::atomic<double> lastBpm { 120.0 };

    HostPrograms programs;      // last member: destroyed first

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LowWalkerProcessor)
};
