#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "DSP/FmEngine.h"
#include "DSP/Fx.h"
#include "Presets.h"

class GlassKeysProcessor : public juce::AudioProcessor
{
public:
    GlassKeysProcessor();
    ~GlassKeysProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Glass Keys"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return (int) gk::factoryPresets().size(); }
    int getCurrentProgram() override { return juce::jmax (0, currentPreset.load()); }
    void setCurrentProgram (int index) override { loadFactoryPreset (index); }
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // presets
    void loadFactoryPreset (int index);
    bool saveUserPreset (const juce::File& file);
    bool loadUserPreset (const juce::File& file);
    static juce::File userPresetDir();
    // DX7 import (message thread only): reads a .syx / raw dump, keeps its voices for the preset menu and loads the first one.
    bool importDxFile (const juce::File& file, juce::String& message);
    const std::vector<gk::Preset>& getImportedVoices() const { return imported; }
    void loadImportedVoice (int index);
    juce::String getPresetName() const { const juce::ScopedLock sl (nameLock); return presetName; }
    int getCurrentPresetIndex() const { return currentPreset.load(); }

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;
    std::atomic<float> meterL { 0.f }, meterR { 0.f };
    std::atomic<int> voiceCount { 0 };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void setPresetName (const juce::String& n) { const juce::ScopedLock sl (nameLock); presetName = n; }
    void setPatchValues (const gk::Patch& p);
    void readPatch();

    std::vector<gk::Preset> imported;
    gk::Engine engine;
    gk::Patch patch;
    gk::Chorus chorus;
    gk::PingPongDelay delay;
    juce::Reverb reverb;
    std::array<std::atomic<float>*, gk::kNumParams> raw {};
    std::vector<float> outL, outR, wetL, wetR;
    juce::SmoothedValue<float> masterGain, revMix;
    double sr = 44100.0;

    std::atomic<int> currentPreset { -1 };
    juce::String presetName { "Init" };
    mutable juce::CriticalSection nameLock;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (GlassKeysProcessor)
};
