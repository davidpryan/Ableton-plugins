#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HostPrograms.h"
#include <juce_dsp/juce_dsp.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <atomic>
#include <memory>
#include "Params.h"
#include "Morph.h"
#include "PresetManager.h"
#include "DSP/MistEngine.h"

class GranularMistAudioProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    GranularMistAudioProcessor();
    ~GranularMistAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Granular Mist"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram (int i) override { programs.select (i); }
    const juce::String getProgramName (int i) override { return programs.getName (i); }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- API used by the editor ----
    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    mist::MorphState morph;
    mist::PresetManager presets;

    const mist::MistEngine& getEngine() const noexcept { return engine; }

    /** Real value the engine received for a float parameter in the last block (morphed when morph is on). */
    float getEffectiveValue (int def) const noexcept { return effectiveReal[(size_t) def].load (std::memory_order_relaxed); }
    /** Normalised morphed value, or a negative number when the parameter is not being morphed right now. */
    float getMorphedNorm (int def) const noexcept { return morphedNorm[(size_t) def].load (std::memory_order_relaxed); }

    // sample mode
    void loadSampleFile (const juce::File& f);          // message thread; decodes in the background
    juce::String getSampleName() const;
    juce::String getSamplePath() const;
    bool isSampleLoading() const noexcept { return sampleLoading.load(); }
    double getSampleSeconds() const noexcept { return sampleSeconds.load(); }
    enum SampleError { SampleOk = 0, SampleMissing = 1, SampleUnreadable = 2 };
    /** Why the last requested sample is not playing (file moved / deleted, or not a readable audio file). */
    int getSampleError() const noexcept { return sampleError.load(); }

    // A/B compare: the live state is slot A or B; toggleAB() swaps it with the stored other slot.
    void toggleAB();
    bool isSlotB() const noexcept { return slotB; }
    void copyToOtherSlot();

    // remembered editor size
    int uiWidth = 1000, uiHeight = 640;

    juce::ValueTree getFullState();
    void setFullState (const juce::ValueTree&);

private:
    void timerCallback() override;
    void fillParams (mist::MistParams& p);

    mist::MistEngine engine;
    std::vector<std::atomic<float>*> raw;                 // by def index
    std::vector<juce::RangedAudioParameter*> prm;
    std::array<std::atomic<float>, mist::kMaxDefs> effectiveReal, morphedNorm;
    std::vector<float> scratchIn[2], scratchOut[2];
    int lastLatencyMode = -1;

    // sample hand-over: loader thread -> pending (SpinLock) -> audio thread -> retire slot -> freed on the message thread
    class SampleThread;
    std::unique_ptr<SampleThread> sampleThread;
    std::shared_ptr<const mist::SampleData> pendingSample, retireSlot, heldRetired;
    juce::SpinLock sampleLock;
    mutable juce::CriticalSection pathLock;
    juce::String samplePath;
    std::atomic<bool> sampleLoading { false };
    std::atomic<double> sampleSeconds { 0.0 };
    std::atomic<int> sampleError { SampleOk };

    juce::ValueTree otherSlot;
    bool slotB = false;

    HostPrograms programs;   // last member: destroyed first


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GranularMistAudioProcessor)
};
