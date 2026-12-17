#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include "HarmonicEngine.h"
#include "Resynth.h"
#include "FactoryPresets.h"

class HarmonicSynthProcessor : public juce::AudioProcessor
{
public:
    HarmonicSynthProcessor();
    ~HarmonicSynthProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Harmonic Synth"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    // Spectra and the resynthesis table: call from the message thread. They update the engine
    // (lock-free) and the saved state.
    void setSpectrum (int slot, const hs::Spectrum&);
    hs::Spectrum getSpectrum (int slot) const { return synth.getSpectrum (slot); }
    void setTable (const hs::Table&);
    const hs::Table& getTable() const { return tableCopy; }
    int tableVersion() const { return tableVer; }
    // Analyses an audio file into the resynthesis table and switches Source to Resynth.
    // Returns an empty string on success, otherwise what went wrong.
    juce::String importAudio (const juce::File&);
    juce::String importInfo() const;

    const hs::Synth& engine() const { return synth; }
    hs::Params readParams() const;
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void handleMidi (const juce::MidiMessage&);
    void applySpectraFromState();
    void setParam (const char* id, float value);

    hs::Synth synth;
    hs::Table tableCopy;
    int tableVer = 0;
    double sr = 44100;
    std::array<std::atomic<float>*, hs::NumParams> ptr {};

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HarmonicSynthProcessor)
};
