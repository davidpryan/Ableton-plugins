#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "LooperEngine.h"
#include "Fx.h"
#include "Presets.h"

class TideLooperProcessor : public juce::AudioProcessor
{
public:
    TideLooperProcessor();
    ~TideLooperProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Tide Looper"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 30.0; }
    int getNumPrograms() override { return (int) tide::factoryPresets().size(); }
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int i) override { applyFactory (i); }
    const juce::String getProgramName (int i) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // presets
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    // UI feed
    tide::LooperEngine engine;
    std::atomic<float> outLevel { 0.f };
    std::atomic<float> trackLevel[tide::kTracks];
    std::atomic<double> uiBpm { 120.0 }, uiBeatsPerBar { 4.0 };
    std::atomic<bool> uiHostPlaying { false };
    // loop audio saved with the session: false if the last save had to leave a loop out (size cap)
    std::atomic<bool> loopsSaveTruncated { false };
    static constexpr size_t kMaxSavedLoopBytes = 24u * 1024u * 1024u; // 16-bit PCM, before base64

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static bool isButtonId (const juce::String& id);

private:
    struct Btn { std::atomic<float>* p = nullptr; bool prev = false; };
    Btn recBtn[tide::kTracks], stopBtn[tide::kTracks], clearBtn[tide::kTracks];
    Btn undoBtn, redoBtn, stopAllBtn, playAllBtn, clearAllBtn;
    static bool edge (Btn& b) { const bool now = b.p->load() > 0.5f; const bool r = now && ! b.prev; b.prev = now; return r; }

    std::atomic<float>*pBars, *pQuant, *pCountIn, *pAfterRec, *pMode, *pFeedback, *pInGain, *pMonitor, *pMaster,
        *pGuide, *pGPattern, *pGVol, *pInFx, *pInFxAmt, *pInFxRate;
    std::atomic<float>*pLevel[tide::kTracks], *pPan[tide::kTracks], *pRev[tide::kTracks], *pSpeed[tide::kTracks],
        *pFx[tide::kTracks], *pFxAmt[tide::kTracks], *pFxRate[tide::kTracks], *pTrkIn[tide::kTracks], *pSrc[tide::kTracks];

    tide::FxUnit inFx, trackFx[tide::kTracks];
    tide::RhythmGuide guide;
    juce::SmoothedValue<float> sLevel[tide::kTracks], sPan[tide::kTracks], sIn, sMaster;
    double sr = 44100.0, lastBpm = 120.0;
    float panL[tide::kTracks] = {}, panR[tide::kTracks] = {}, panLast[tide::kTracks] = { 9.f, 9.f, 9.f, 9.f, 9.f };
    bool prepared = false;
    std::unique_ptr<std::array<tide::LoopData, tide::kTracks>> pendingLoops; // restored state waiting for prepareToPlay
    void applyLoops (std::array<tide::LoopData, tide::kTracks>& loops);

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TideLooperProcessor)
};
