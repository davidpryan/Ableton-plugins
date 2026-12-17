#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HostPrograms.h"
#include <atomic>
#include "ParamLayout.h"
#include "PresetManager.h"
#include "DSP/Engine.h"

struct UiMeters
{
    float inPk[2] {}, outPk[2] {};
    float compGr = 0, tsGain = 0, clipRed = 0, scPk = 0;
    float bandGr[8] {}, bandLvl[8] {};
    float ottGr[3] {};
};

class CompressorProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    CompressorProcessor();
    ~CompressorProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Compressor"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram (int i) override { programs.select (i); }
    const juce::String getProgramName (int i) override { return programs.getName (i); }
    void changeProgramName (int, const juce::String&) override {}
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter (cmp::kParamDefs[cmp::bypass].id); }
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- editor API
    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    cmp::PresetManager presets;

    /** Returns peaks since the previous call (resets the accumulators). */
    UiMeters takeMeters();
    /** Copies the latest 2048 mono output samples (oldest first). Returns false if not yet filled. */
    void copyScope (float* dest, int n) const;
    double getSampleRateHz() const noexcept { return sampleRateHz; }
    bool isSidechainConnected() const noexcept { return scConnected.load(); }
    int getReportedLatency() const noexcept { return getLatencySamples(); }

    void toggleAB();
    bool isSlotB() const noexcept { return slotB; }
    void copyToOtherSlot();

private:
    void handleAsyncUpdate() override;
    static void maxStore (std::atomic<float>& a, float v) noexcept;
    static void absMaxStore (std::atomic<float>& a, float v) noexcept;

    cmp::Engine engine;
    std::array<std::atomic<float>*, cmp::kNumParams> raw {};
    float values[cmp::kNumParams] {};
    std::vector<float> monoR, scR;
    double sampleRateHz = 48000;
    std::atomic<int> wantedLatency { 0 };
    std::atomic<bool> scConnected { false };

    std::atomic<float> mInPk[2], mOutPk[2], mGr, mTs, mClip, mSc, mBandGr[8], mBandLvl[8], mOttGr[3];
    std::array<float, 8192> scope {};
    std::atomic<int> scopeW { 0 };

    juce::ValueTree otherSlot;
    bool slotB = false;

    HostPrograms programs;   // last member: destroyed first


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CompressorProcessor)
};
