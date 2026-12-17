#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HostPrograms.h"
#include <thread>
#include "Params.h"
#include "DSP/EqEngine.h"
#include "DSP/Analyzer.h"
#include "DSP/Registry.h"
#include "DSP/Response.h"
#include "DSP/MaskingMap.h"

class PrismEqProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    PrismEqProcessor();
    ~PrismEqProcessor() override;

    void prepareToPlay (double sr, int block) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using juce::AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Prism EQ"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram (int i) override { programs.select (i); }
    const juce::String getProgramName (int i) override { return programs.getName (i); }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    void updateTrackProperties (const TrackProperties&) override;

    // ---- shared with the editor ----
    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState apvts;
    params::Cache pc;
    prism::EqEngine engine;
    prism::AnalyzerCore analyzer;
    std::shared_ptr<prism::InstanceInfo> instance;
    std::atomic<float> inPeak { 0.f }, outPeak { 0.f };
    std::atomic<bool> scConnected { false };
    double sampleRate() const { return fs.load(); }

    // UI settings (persisted in the state tree)
    std::atomic<int> anaRes { 2 }, anaSpeed { 2 };
    int anaMode = 3;          // 0 off, 1 pre, 2 post, 3 pre+post, 4 sidechain
    int anaTilt = 1;          // 0: 0 dB/oct, 1: 3, 2: 4.5, 3: 6
    int anaRange = 1;         // 0: 60 dB, 1: 90 dB, 2: 120 dB
    int dbRange = 2;          // 0: 3, 1: 6, 2: 12, 3: 30
    bool pianoOn = true;
    bool freeze = false;
    int abSlot = 0;

    // ---- smart / match / registry ----
    enum Capture { CapNone = 0, CapSmart, CapMatchSource, CapMatchRef };
    void beginCapture (Capture c, bool fromSidechain = false);
    void endCapture();
    Capture currentCapture() const { return capture.load(); }
    bool hasSmartData() const { return smartHas; }
    bool hasMatchSource() const { return matchHasSrc; }
    bool hasMatchRef() const { return matchHasRef; }
    void clearSmart();
    void clearMatch();
    void getSmartCurve (double* out60) const;        // correction at the current amount (dB per learn band)
    void getMatchCurve (double* out60) const;
    int applySuggestions (bool fromMatch);           // writes bands, returns how many
    void requestRecompute() { dirtyAll = true; }
    // masking map (0..1 per learn band) and the cuts it suggests
    void getMaskingMap (float* out) const { for (int b = 0; b < prism::kLearnBands; ++b) out[b] = maskUi[(size_t) b].load (std::memory_order_relaxed); }
    int applyMaskCuts();                             // writes bell cuts into free slots, returns how many
    int maskingSources() const { return maskSources.load(); }
    void setInstanceName (const juce::String& n);
    juce::String getInstanceName() const { return juce::String (prism::Registry::get().getName (instance)); }
    void copyAB (int from, int to);
    void switchAB();
    juce::ValueTree& stateRef() { return apvts.state; }
    void loadExtraState();
    void saveExtraState();
    void applyPresetState (const juce::ValueTree& v);

    juce::StringArray presetNames;

private:
    void handleAsyncUpdate() override { setLatencySamples (engine.getLatency()); }
    void workerLoop();
    void recompute();
    void exportToRegistry();

    std::atomic<double> fs { 44100.0 };
    prism::EngineParams ep;
    static constexpr int kRawBands = 15;
    static constexpr int kRawSize = prism::kBands * kRawBands + 40 + prism::kSpacerBands + prism::kSmartBands + prism::kMatchBands + prism::W2Count;
    std::vector<float> lastRaw, raw;   // allocated in prepareToPlay, reused by processBlock
    std::array<std::atomic<float>, prism::kSmartBands> smartFit;      // fitted gains at 100 %
    std::array<std::atomic<float>, prism::kMatchBands> matchFit;
    std::array<std::atomic<float>, prism::kLearnBands> maskUi;
    std::atomic<int> maskSources { 0 };
    void updateMaskingMap();
    mutable juce::SpinLock curveLock;
    double smartCorr[prism::kLearnBands] {}, matchCorr[prism::kLearnBands] {};
    float smartLearned[prism::kLearnBands] {}, matchSrc[prism::kLearnBands] {}, matchRef[prism::kLearnBands] {};
    bool smartHas = false, matchHasSrc = false, matchHasRef = false;
    std::atomic<Capture> capture { CapNone };
    std::atomic<bool> dirtyAll { true };
    std::atomic<bool> captureEnded { false };
    int lastLatency = -1;
    juce::ValueTree abState[2];
    std::string trackName;

    std::thread worker;
    std::atomic<bool> quitWorker { false };

    HostPrograms programs;   // last member: destroyed first


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PrismEqProcessor)
};
