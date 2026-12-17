#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HeadphoneRoom.h"

// What the editor reads from the audio thread: plain atomics, no locks.
struct UiData
{
    std::atomic<float> peakL { 0.f }, peakR { 0.f }, headroomDb { 0.f };
};

class HeadphoneRoomProcessor : public juce::AudioProcessor
{
public:
    HeadphoneRoomProcessor();
    ~HeadphoneRoomProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Headphone Room"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 1.5; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // Current parameter values as engine settings (safe from any thread).
    hr::Settings settings() const;

    UiData ui;
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    hr::Engine engine;
    std::atomic<float> *pMode {}, *pPhone {}, *pAmount {}, *pTarget {}, *pXfeed {}, *pXcut {}, *pRoom {}, *pAngle {}, *pDist {}, *pMix {},
                       *pBass {}, *pPresence {}, *pAir {}, *pHeadroom {}, *pOutput {}, *pMono {}, *pSwap {}, *pBypass {};
    juce::AudioBuffer<float> dry;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HeadphoneRoomProcessor)
};
