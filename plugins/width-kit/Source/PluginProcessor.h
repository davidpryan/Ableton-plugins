#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "WidthEngine.h"
#include "FactoryPresets.h"

class WidthKitProcessor : public juce::AudioProcessor
{
public:
    WidthKitProcessor();
    ~WidthKitProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Width Kit"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.1; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // user presets (plain XML files in Documents/Width Kit/Presets)
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    // metering / goniometer feed (written on the audio thread, read by the editor)
    static constexpr int kScopePoints = 256;
    std::atomic<float> outLevelL { 0.f }, outLevelR { 0.f }, correlation { 1.f };
    std::array<std::atomic<float>, kScopePoints> scopeM, scopeS;
    std::atomic<int> scopeWrite { 0 };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    widthkit::Engine engine;
    double sr = 44100;
    int scopeCounter = 0;
    std::atomic<float>*pWidener, *pAmount, *pDetune, *pHaas, *pHaasSide, *pMid, *pSide, *pWLo, *pWMid, *pWHi,
                      *pXLo, *pXHi, *pMonoBelow, *pMono, *pOut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WidthKitProcessor)
};
