#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine/BreakEngine.h"
#include "FactoryPresets.h"

inline juce::String bsNoteName (int n)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 2);   // Ableton convention: C3 = 60
}

class BreakSamplerProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster
{
public:
    BreakSamplerProcessor();
    ~BreakSamplerProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Break Sampler"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- sample + slices (message thread) ----
    bool loadAudioFile (const juce::File&);
    void loadDemo();
    std::shared_ptr<const bsm::Model> getModel() const;
    void autoSlice();                          // from the slice mode / divisions / sensitivity parameters
    void setSlices (std::vector<bsm::Slice>);
    void addMarker (int samplePos);
    void removeMarker (int sliceIndex);        // merges the slice into the previous one
    void moveMarker (int sliceIndex, int newStart);
    int getSelectedSlice() const { return selectedSlice.load(); }
    void setSelectedSlice (int i);
    juce::String getSampleName() const;

    // ---- pattern ----
    bsm::Step getStep (int i) const { return bsm::unpackStep (steps[(size_t) i].load()); }
    void setStep (int i, const bsm::Step& s) { steps[(size_t) i].store (bsm::packStep (s)); }
    bsm::Pattern getPattern() const;
    void setPattern (const bsm::Pattern&);
    void generate (int kind);                  // 0 original, 1 shuffle, 2 random, 3 roll, 4 clear

    // ---- sound models / presets ----
    void applyColourModel (int index);
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init Break" };

    // ---- for the UI ----
    juce::MidiKeyboardState keyState;
    std::atomic<float> outLevel { 0.f };
    std::atomic<int> playSlice { -1 };
    std::atomic<int> playStep { -1 };
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    static constexpr int kVoices = 16, kMaxEvents = 512, kMaxPending = 96;
    struct Ev { int pos = 0, kind = 0, a = 0; float vel = 1.f; bool reverse = false; int pitch = 0; };
    struct Pend { double left = 0; int slice = 0; float vel = 1.f; bool reverse = false; int pitch = 0; };

    void installData (std::shared_ptr<bsm::Sample>, const std::vector<bsm::Slice>* slices);
    std::shared_ptr<bsm::Sample> makeSample (const juce::AudioBuffer<float>&, double sr, const juce::String& name) const;
    void setModel (std::shared_ptr<const bsm::Model>);
    void syncModel();
    void markManual();
    void trigger (int slice, float vel, int pitch, bool reverse, bool fromSeq, int note);
    void noteOffMidi (int note);
    float velGain (float v) const { const float a = *pVel; return (1.f - a) + a * v; }
    bsm::ColourParams colourParams() const;
    int stepsPerBeat() const { static const int t[] = { 2, 4, 8 }; return t[juce::jlimit (0, 2, juce::roundToInt (pGrid->load()))]; }
    juce::MemoryBlock encodeAudio (const bsm::Sample&) const;
    std::shared_ptr<bsm::Sample> decodeAudio (const void*, size_t, const juce::String& name) const;

    juce::AudioFormatManager formats;
    mutable juce::SpinLock modelLock;
    std::shared_ptr<const bsm::Model> pending, live;
    std::vector<std::shared_ptr<const bsm::Model>> retired;
    std::atomic<int> modelVersion { 0 };
    int liveVersion = -1;
    juce::MemoryBlock cachedAudio;
    bool cachedAudioValid = false;

    std::array<bsm::SliceVoice, kVoices> voices;
    std::array<std::atomic<uint32_t>, bsm::kSteps> steps;
    std::array<Ev, kMaxEvents> events;
    std::array<Pend, kMaxPending> pend;
    int numPend = 0;
    bsm::SamplerColour colour;
    bsm::ColourParams lastColour;
    bool colourDirty = true;
    bsm::Rng rng { 99 };
    uint32_t stamp = 0;
    double sr = 44100.0;
    double freeSteps = 0.0, hostBpmNow = 120.0;
    long long lastK = -1;
    bool seqWasActive = false;
    double expectedStart = 0.0;
    std::atomic<int> selectedSlice { 0 };
    juce::SmoothedValue<float> gainSmooth;
    juce::AudioBuffer<float> scratch;

    std::atomic<float> *pBits, *pRate, *pFilter, *pDrive, *pNoise, *pAlias, *pCompand, *pMix, *pTune, *pLength, *pDecay, *pGain, *pFit, *pSrcBpm,
        *pChoke, *pGate, *pVel, *pSliceMode, *pDiv, *pSens, *pRun, *pGrid, *pSteps, *pSwing, *pBpm;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BreakSamplerProcessor)
};
