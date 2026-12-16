#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine/SliceModel.h"
#include "Engine/SliceVoice.h"
#include "Engine/DemoVocal.h"
#include "FactoryPresets.h"

inline juce::String vsNoteName (int n)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return juce::String (names[((n % 12) + 12) % 12]) + juce::String (n / 12 - 2);   // Ableton convention: C3 = 60
}

class VocalSlicerProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster
{
public:
    VocalSlicerProcessor();
    ~VocalSlicerProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Vocal Slicer"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 5.0; }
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
    std::shared_ptr<const vs::Model> getModel() const;
    void setSlices (std::vector<vs::Slice>);                 // keeps the audio, replaces the slice list
    void autoSlice();                                         // from the sliceMode / sensitivity / divisions parameters
    void editSlice (int index, vs::Slice s);
    void addMarker (int samplePos);
    void removeMarker (int sliceIndex);                       // merges slice into the previous one
    void moveMarker (int sliceIndex, int newStart);
    int  getSelectedSlice() const { return selectedSlice.load(); }
    void setSelectedSlice (int i);
    float getSlicePitchHz (int i) const;
    void setRootFromSlice (int i);
    bool writeSliceMidiFile (const juce::File&) const;
    juce::String getSampleName() const;

    // ---- presets ----
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    // ---- for the UI ----
    juce::MidiKeyboardState keyState;
    std::atomic<float> outLevel { 0.f };
    std::atomic<int> playSlice { -1 };
    std::atomic<double> playPos { -1.0 };
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    static constexpr int kVoices = 24, kPoly = 16;
    void installData (std::shared_ptr<vs::SampleData>, const std::vector<vs::Slice>* slices);
    std::shared_ptr<vs::SampleData> makeSampleData (const juce::AudioBuffer<float>&, double sr, const juce::String& name) const;
    void markManual();
    void setModel (std::shared_ptr<const vs::Model>);
    void syncModel();
    void handleMidi (const juce::MidiMessage&);
    void noteOn (int note, float vel);
    void noteOff (int note);
    float ratioFor (int note) const;
    vs::VoiceParams gatherParams() const;
    juce::MemoryBlock encodeAudio (const vs::SampleData&) const;
    std::shared_ptr<vs::SampleData> decodeAudio (const void*, size_t, const juce::String& name) const;

    juce::AudioFormatManager formats;
    mutable juce::SpinLock modelLock;
    std::shared_ptr<const vs::Model> pending, live;
    std::vector<std::shared_ptr<const vs::Model>> retired;
    std::atomic<int> modelVersion { 0 };
    int liveVersion = -1;
    juce::MemoryBlock cachedAudio;          // FLAC of the current sample (embedded in plug-in state)
    bool cachedAudioValid = false;

    std::array<vs::SliceVoice, kVoices> voices;
    std::vector<int> heldNotes;
    uint32_t stamp = 0;
    bool sustainDown = false;
    float bendSemis = 0.f;
    double sr = 44100.0;
    std::atomic<int> selectedSlice { 0 };
    std::atomic<double> hostBpm { 120.0 };
    juce::SmoothedValue<float> gainSmooth;
    juce::AudioBuffer<float> scratch;

    std::atomic<float> *pMode, *pRoot, *pTune, *pFine, *pLock, *pFormant, *pA, *pD, *pS, *pR, *pGlide, *pMono, *pReverse, *pOneShot, *pVel, *pGain,
        *pSliceMode, *pSens, *pDiv;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalSlicerProcessor)
};
