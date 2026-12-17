#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <memory>
#include "TuningEngine.h"

class TuningLabProcessor : public juce::AudioProcessor
{
public:
    TuningLabProcessor();
    ~TuningLabProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Tuning Lab"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // user presets (plain XML files in Documents/Tuning Lab/Presets)
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "12-TET (standard)" };

    // Scala import (message thread). Returns an empty string on success, otherwise an error message.
    juce::String loadScalaText (const juce::String& text, bool selectIt = true);
    std::shared_ptr<const tuninglab::Scale> getActiveScale() const;   // message thread: scale currently in use
    int customScaleIndex() const { return (int) tuninglab::getScalePresets().size(); }

    // read by the editor
    std::atomic<int> lastDegree { -1 }, lastKey { -1 }, heldCount { 0 };
    std::atomic<float> lastTarget { 0.f };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    tuninglab::Retuner retuner;
    tuninglab::PreviewSynth preview;
    juce::MidiBuffer outMidi;
    juce::SmoothedValue<float> sLevel;
    double sr = 44100;
    bool needConfig = true, wasMpe = true;
    int lastBend = -1, held = 0;

    std::shared_ptr<const tuninglab::Scale> customScale;          // written on the message thread, read with atomic_load
    std::vector<std::shared_ptr<const tuninglab::Scale>> retired; // keeps replaced scales alive so the audio thread never frees them
    juce::String customText;

    std::atomic<float>*pScale, *pTonic, *pMapping, *pBend, *pRef, *pFine, *pPreview, *pLevel, *pMpe;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TuningLabProcessor)
};
