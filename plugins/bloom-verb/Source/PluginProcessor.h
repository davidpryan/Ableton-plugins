#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HostPrograms.h"
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "Params.h"
#include "PresetManager.h"
#include "DSP/BloomEngine.h"

class BloomVerbAudioProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    BloomVerbAudioProcessor();
    ~BloomVerbAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Bloom Verb"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram (int i) override { programs.select (i); }
    const juce::String getProgramName (int i) override { return programs.getName (i); }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- API used by the editor ----
    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    bloom::PresetManager presets;

    float getOutputLevel() const noexcept { return outLevel.load(); }   // 0..1 smoothed peak of wet output
    float getInputLevel()  const noexcept { return inLevel.load(); }    // 0..1 smoothed peak of input

    /** Load a user impulse response (any JUCE-readable audio file). Also switches irSelect to "User File". */
    void loadUserIR (const juce::File& f);
    juce::String getUserIRName() const { return userIRName; }
    bool isIRBuilding() const noexcept { return irBuilding.load(); }

    // A/B compare: slot A is the live state; toggleAB() swaps the live state with the stored other slot.
    void toggleAB();
    bool isSlotB() const noexcept { return slotB; }
    void copyToOtherSlot();     // copy live state into the stored other slot

private:
    void handleAsyncUpdate() override;
    void requestIRRebuild();
    void updateEngineParams (const juce::AudioPlayHead::PositionInfo* pos);

    bloom::BloomEngine engine;
    bloom::EngineParams ep;
    std::atomic<float> outLevel { 0.f }, inLevel { 0.f };
    juce::String userIRName;
    juce::File userIRFile;
    std::atomic<bool> irBuilding { false };
    std::atomic<bool> irDirty { true };
    juce::ValueTree otherSlot;
    bool slotB = false;

    // IR build thread plumbing
    class IRThread;
    std::unique_ptr<IRThread> irThread;
    std::shared_ptr<bloom::ConvPack> readyIR;
    juce::SpinLock irLock;
    std::vector<std::shared_ptr<bloom::ConvPack>> graveyard;
    double currentSampleRate = 48000.0;
    struct Raw;
    std::unique_ptr<Raw> raw;
    juce::CriticalSection userIRLock;
    std::vector<float> scratchIn[2], scratchOut[2];
    int lastIRKey = -1; float lastStretch = -1, lastLength = -1;

    HostPrograms programs;   // last member: destroyed first


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BloomVerbAudioProcessor)
};
