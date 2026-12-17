#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "AlignEngine.h"

// Everything the editor reads from the audio thread: plain atomics, no locks.
struct UiData
{
    static constexpr int kHist = 240;   // Timing history points, one every 25 ms (6 s)
    std::array<std::atomic<float>, kHist> histRaw {}, histApplied {}, histLead {}, histIn {}, histOut {};
    std::atomic<int> histWrite { 0 };
    std::atomic<float> corrRaw { 0.f }, corrLive { 0.f };      // live correlation with the reference: as recorded / after Align
    std::atomic<float> rawMs { 0.f }, appliedMs { 0.f }, confidence { 0.f }, gateDb { 0.f };
    std::atomic<float> spreadIn { 0.f }, spreadOut { 0.f };    // Timing: average |offset| over the history, before / after
    std::atomic<int> sidechainOn { 0 };
    // Phase analysis progress: 0 idle, 1 waiting for signal, 2 capturing, 3 analysing, 4 done, 5 failed
    std::atomic<int> analyseState { 0 };
    std::atomic<float> captureProgress { 0.f };
};

class AlignProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    AlignProcessor();
    ~AlignProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Align"; }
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

    void requestAnalyse();          // Phase mode: capture 1.5 s of main + reference and analyse it
    int modeIndex() const { return (int) pMode->load(); }
    double sampleRate() const { return sr; }

    UiData ui;
    al::PhaseResult shown;          // last analysis; written and read on the message thread only
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void handleAsyncUpdate() override;
    int latencyFor (int mode) const;
    void runAnalysis();

    struct Worker : juce::Thread
    {
        explicit Worker (AlignProcessor& p) : juce::Thread ("Align analysis"), owner (p) {}
        void run() override;
        AlignProcessor& owner;
    };
    Worker worker { *this };

    al::Delay mainDelay[2], refDelay[2], refGateDelay;
    al::Biquad allpass[2];
    al::TimingAligner timing;
    std::vector<float> capMain, capRef;
    int capPos = 0;
    al::PhaseResult pending;
    std::atomic<bool> resultReady { false }, analyseReq { false };

    std::atomic<float> *pMode {}, *pShift {}, *pPolarity {}, *pStrength {}, *pMaxShift {}, *pResponse {}, *pTrim {},
                       *pListen {}, *pApOn {}, *pApFreq {}, *pApQ {}, *pBypass {};
    double sr = 48000.0;
    int activeMode = -1, look = 0;     // audio thread
    std::atomic<int> latencyWanted { 0 };
    double shiftNow = 0;
    float apF = -1, apQ = -1, polNow = 1.f, apMix = 0.f, gateEnv = 0.f, gatePeak = 0.f, gateGain = 1.f;
    double sAB = 0, sAA = 0, sBB = 0, sRB = 0, sRR = 0;   // live correlation accumulators
    float envLead = 0, envIn = 0, envOut = 0, pkLead = 0, pkIn = 0, pkOut = 0;
    int histCount = 0, histEvery = 1200;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AlignProcessor)
};
