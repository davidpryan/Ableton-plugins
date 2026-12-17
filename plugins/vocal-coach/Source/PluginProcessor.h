#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine/CoachCore.h"
#include "Presets.h"

class VocalCoachProcessor : public juce::AudioProcessor
{
public:
    VocalCoachProcessor();
    ~VocalCoachProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Vocal Coach"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- message-thread API used by the editor
    void startRun()   { core.requestStart(); }
    void stopRun()    { core.requestStop(); }
    void resetRange() { core.requestResetRange(); }
    void resetScore() { core.requestResetScore(); }
    void fitToRange();                      // moves Root so the current exercise sits in the comfortable range
    void applyFactory (int index);
    void pollRun();                         // call from a timer: records finished runs and saves progress
    bool runJustFinished() { const bool f = finishedFlag; finishedFlag = false; return f; }
    vc::ScoreSummary lastRun() const { return lastSummary; }
    float bestFor (int ex) const { return ex >= 0 && ex < (int) bests.size() ? bests[(size_t) ex] : 0.f; }
    int runsFor (int ex) const { return ex >= 0 && ex < (int) runs.size() ? runs[(size_t) ex] : 0; }

    vc::CoachCore core;
    std::atomic<float> inLevelDb { -120.f };
    int currentPreset = 0;
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    vc::CoachParams readParams() const;
    void saveProgress();
    void loadProgress (const juce::String& text);
    juce::String progressText();
    static juce::File progressFile();

    std::atomic<float>*pMode, *pEx, *pRoot, *pBpm, *pTol, *pOct, *pGuide, *pGuideVol, *pLoop, *pRange, *pGate,
                      *pTrim, *pMonitor, *pMonVol;
    std::array<float, 64> bests {};
    std::array<int, 64> runs {};
    vc::ScoreSummary lastSummary;
    int seenRuns = 0;
    bool finishedFlag = false, dirty = false;
    juce::uint32 lastSaveMs = 0;
    double sr = 44100;
    std::array<float, 512> mono {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalCoachProcessor)
};
