#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "XRay.h"

// Everything the editor reads from the audio thread: plain atomics, no locks.
struct UiData
{
    struct SideUi
    {
        std::array<std::atomic<float>, xr::kBands> band {};
        std::array<std::atomic<float>, xr::kGonio * 2> gonio {};
        std::atomic<float> corr { 1.f }, width { 0.f }, balance { 0.f }, punch { 0.f }, crest { 0.f }, peak { xr::kFloor }, rms { xr::kFloor };
        std::atomic<int> valid { 0 };
    };
    SideUi side[2];                       // 0 = Before, 1 = After
    std::atomic<float> hostBpm { 0.f };
    std::atomic<int> sidechainOn { 0 }, captured { 0 };
    std::atomic<float> matchDb { 0.f };   // gain the Level Match is applying right now
};

class XRayProcessor : public juce::AudioProcessor
{
public:
    XRayProcessor();
    ~XRayProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "FX X-Ray"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Default"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    void requestCapture() { captureReq = true; }
    double currentBpm() const;

    UiData ui;
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void publish (const xr::Stats&, UiData::SideUi&) const;
    xr::Side before, after;
    xr::Stats frozen;
    std::atomic<bool> captureReq { false };
    std::atomic<float> *pBypass {}, *pSource {}, *pMonitor {}, *pMatch {}, *pTrim {}, *pFreeze {}, *pHostSync {}, *pBpm {};
    float gainNow = 1.f, matchTargetDb = 0.f;
    double sr = 48000.0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (XRayProcessor)
};
