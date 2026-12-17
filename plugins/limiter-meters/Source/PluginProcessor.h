#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Limiter.h"
#include "Meters.h"
#include "Presets.h"

// Everything the editor reads from the audio thread. Plain atomics: no locks on the audio thread.
struct UiData
{
    static constexpr int kCols = 800;          // gain-reduction history: 10 ms per column (8 s)
    static constexpr int kLoudCols = 3600;     // loudness history: 1 s per column (1 hour)
    static constexpr int kSpec = lm::Spectrum::kBinsOut;
    std::atomic<float> inPeak[2] {}, outPeak[2] {}, grNow { 0.f }, grMax { 0.f };
    std::atomic<float> momentary { -120.f }, shortTerm { -120.f }, integrated { -120.f }, lra { 0.f }, maxMomentary { -120.f }, maxShort { -120.f };
    std::atomic<float> truePeak { -120.f }, samplePeak { -120.f }, plr { 0.f }, avgGr { 0.f };
    std::atomic<float> corr { 0.f }, corrAll { 0.f }, monoLoss { 0.f }, width { 0.f }, balance { 0.f }, lowSide { -60.f }, lowCorr { 1.f };
    std::atomic<int> hasLow { 0 };
    std::atomic<double> seconds { 0.0 };
    std::atomic<int> histPos { 0 }, loudPos { 0 }, gonioPos { 0 };
    std::array<std::atomic<float>, kCols> hIn {}, hOut {}, hGr {};
    std::array<std::atomic<float>, kLoudCols> lMom {}, lShort {}, lTp {};
    std::array<std::atomic<float>, lm::StereoMeter::kGonio * 2> gonio {};
    std::array<std::atomic<float>, kSpec> spec {}, specPeak {};
};

class LimiterMetersProcessor : public juce::AudioProcessor
{
public:
    LimiterMetersProcessor();
    ~LimiterMetersProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    void processBlockBypassed (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Limiter and Meters"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // presets: factory list + plain XML files in Documents/Limiter and Meters/Presets
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    // A/B compare
    void toggleAB();
    void copyToOther();
    int activeSlot() const { return abSlot; }

    // meters
    void resetMeters() { resetRequest.fetch_add (1); }
    lm::Measurements measurements() const;
    int targetIndex() const;
    float targetLufs() const;
    float targetTp() const;
    float targetMaxLra() const;
    int streamPlatformIndex() const;
    // set Ceiling to the target true peak and Gain so the integrated loudness lands on the target
    void applyTarget();

    UiData ui;
    juce::UndoManager undo;
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    lm::LimParams readParams() const;
    void runChunk (float* l, float* r, int n, const lm::LimParams&, bool bypass);
    void publishColumn();

    lm::LimiterChain chain;
    std::atomic<bool> chainResetRequest { false };   // set by the message thread (preset load), honoured on the audio thread
    struct RawParams { std::atomic<float> *gain, *ceiling, *lookahead, *attack, *release, *autorelease, *style, *oversample, *truepeak,
                       *linkt, *linkr, *midside, *limiter, *unity, *delta, *dither, *dithershape, *bypass, *source, *streampreview, *streamplat; } rp {};
    lm::LoudnessMeter loud;
    lm::StereoMeter stereo;
    lm::Spectrum spectrum;
    double sr = 44100.0;
    float streamGain = 1.f, streamCoef = 0.001f;   // streaming preview gain (linear) and its smoothing

    // history accumulation
    int colLen = 441, colCount = 0, loudCount = 0, loudLen = 44100;
    float colIn = 0.f, colOut = 0.f, colGr = 0.f, secMom = -120.f, secTp = -120.f;
    double grSum = 0.0; long long grBlocks = 0;
    int seenReset = 0;
    std::atomic<int> resetRequest { 0 };
    float levelIn[2] {}, levelOut[2] {};

    juce::ValueTree abState[2];
    int abSlot = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (LimiterMetersProcessor)
};
