#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <map>
#include <vector>
#include "Parameters.h"
#include "PresetManager.h"
#include "dsp/GhostVoiceEngine.h"

namespace gv
{
// Read-only values the editor polls (~30 Hz) for meters and the pitch display.
struct UiTelemetry
{
    std::atomic<float> inputPeak { 0.0f };     // linear, decays in the editor
    std::atomic<float> outputPeak { 0.0f };
    std::atomic<float> detectedHz { 0.0f };    // 0 when unvoiced
    std::atomic<float> targetHz { 0.0f };      // pitch the lead voice is being moved to (0 when unvoiced)
    std::atomic<bool>  voiced { false };
    std::atomic<int>   midiNote { -1 };        // lead MIDI note held in MIDI mode, -1 if none
    std::atomic<bool>  frozen { false };
    std::atomic<float> riserPhase { 0.0f };    // 0..1 shaped position of the pitch riser
};

class GhostVoiceProcessor : public juce::AudioProcessor
{
public:
    GhostVoiceProcessor();
    ~GhostVoiceProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Ghost Voice"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    // Programs = factory presets, so hosts that list programs see them too.
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- For the editor ----
    juce::AudioProcessorValueTreeState apvts;
    juce::UndoManager undoManager;
    PresetManager presets;
    UiTelemetry telemetry;

    // A/B compare and morph snapshots (Manipulator-style morph uses these).
    // Slot 0 = A, 1 = B. store copies the current parameter values into the slot;
    // recall writes the slot back to the parameters (undoable).
    void storeSnapshot (int slot);
    void recallSnapshot (int slot);
    bool hasSnapshot (int slot) const;
    int  getActiveSlot() const { return activeSlot; }   // which slot A/B compare last recalled
    void setActiveSlot (int s) { activeSlot = s; }

    // Plain-English help for every parameter ID (tooltips / "explain this control").
    static juce::String getHelpText (const juce::String& paramID);

private:
    void updateEngineParams();
    float getValue (const char* id) const;

    void refreshMorphValues (int slot);

    dsp::GhostVoiceEngine engine;
    std::array<juce::ValueTree, 2> snapshots;
    // Plain copies of the morphable values per slot, readable from the audio thread
    std::array<std::vector<std::atomic<float>>, 2> morphValues;
    std::array<std::atomic<bool>, 2> hasMorph { { false, false } };
    int activeSlot = 0;

    // Looked up with String == const char* comparisons, so the audio thread never builds a juce::String
    // (a std::map<String> lookup from a const char* allocates a temporary String on every call).
    std::vector<std::pair<juce::String, std::atomic<float>*>> raw;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GhostVoiceProcessor)
};
} // namespace gv
