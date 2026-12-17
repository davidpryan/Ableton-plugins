#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HostPrograms.h"
#include "Params.h"
#include "PresetManager.h"
#include "ReferenceTrack.h"
#include "AiCoach.h"
#include "Core/Analyzer.h"
#include "Core/Advisor.h"
#include "Core/Energy.h"

class StyleCoachProcessor : public juce::AudioProcessor
{
public:
    StyleCoachProcessor();
    ~StyleCoachProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Style Coach"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram (int i) override { programs.select (i); }
    const juce::String getProgramName (int i) override { return programs.getName (i); }
    void changeProgramName (int, const juce::String&) override {}
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter (sc::kParamDefs[sc::pBypass].id); }
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- editor API
    juce::AudioProcessorValueTreeState apvts;
    sc::PresetManager presets;
    sc::ReferenceLibrary references;
    sc::AiCoach ai;

    int param (int idx) const noexcept { return (int) std::lround (raw[(size_t) idx]->load()); }
    float paramF (int idx) const noexcept { return raw[(size_t) idx]->load(); }
    void setParam (int idx, float value);

    /** Mix analysis for the chosen window (long-term or last 10 s). */
    sc::Snapshot mixSnapshot() const;
    std::vector<float> loudnessHistory() const;   // short-term LUFS, one value per 100 ms, last 30 s
    void requestReset() noexcept { resetRequested = true; }

    /** Arrangement energy map: the template in use (null when Off or none fits), the report and the live alerts. */
    const sc::GenreTemplate* activeTemplate() const;
    sc::ArrangementReport arrangementReport() const;   // cached, recomputed when a slice arrives or the template changes
    sc::AlertEngine alerts() const;
    int energyVersion() const noexcept { return energyVer.load(); }

    /** The target currently selected (a built-in, the custom one, or the loaded reference). */
    sc::Target currentTarget() const;
    sc::Target selectedStyleTarget() const;       // ignores Compare To
    bool referenceSnapshot (sc::Snapshot& out, juce::String& name) const;
    sc::AdvisorInput advisorInput() const;

    void setCustomTarget (const sc::Target& t);
    bool hasCustomTarget() const;
    sc::Target getCustomTarget() const;

    /** Measurements, target and tips as JSON for the AI coach. */
    juce::String analysisJson() const;

    double getRefPositionSeconds() const noexcept { return refPosSec.load(); }
    void seekReference (double seconds) noexcept { seekRequest = seconds; }
    float getRefGainDb() const noexcept { return refGainDb.load(); }
    bool isMonitoringReference() const noexcept { return monitorRef.load(); }
    int getDroppedFrames() const noexcept { return ring.dropped.load(); }

private:
    class AnalysisThread;
    friend class AnalysisThread;

    void renderReference (juce::AudioBuffer<float>& refOut, int n, bool hostPlaying, bool advanceOnly);
    void applyListen (juce::AudioBuffer<float>& buf, int mode);

    std::array<std::atomic<float>*, sc::kNumParams> raw {};
    sc::StereoRing ring;
    std::unique_ptr<AnalysisThread> analysis;
    std::atomic<bool> resetRequested { false };

    mutable juce::SpinLock snapLock;
    sc::Snapshot snapLong, snapRecent;
    std::vector<float> history;
    mutable juce::CriticalSection energyLock;
    sc::EnergyMap energyMap;
    sc::AlertEngine alertEngine;
    std::atomic<int> energyVer { 0 };
    mutable sc::ArrangementReport cachedReport;
    mutable int cachedVer = -1, cachedTemplate = -2;

    std::atomic<float> mixLufsLong { -120.f }, mixLufsRecent { -120.f };

    mutable juce::CriticalSection customLock;
    sc::Target customTarget;
    bool customValid = false;

    // reference playback (audio thread)
    double refPos = 0;
    std::atomic<double> refPosSec { 0 }, seekRequest { -1 };
    std::atomic<float> refGainDb { 0 };
    std::atomic<bool> monitorRef { false };
    juce::SmoothedValue<float> refGain, refMix;
    juce::AudioBuffer<float> refBuffer;
    bool wasPlaying = false;
    double sr = 48000;

    sc::Biquad listenLp[2][2], listenHp[2][2], listenBandLp[2][2], listenBandHp[2][2];
    int lastListen = 0;

    HostPrograms programs;   // last member: destroyed first


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StyleCoachProcessor)
};
