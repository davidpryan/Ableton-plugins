#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "BodyEngine.h"
#include "FactoryPresets.h"

class AcousticBodyProcessor : public juce::AudioProcessor
{
public:
    AcousticBodyProcessor();
    ~AcousticBodyProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Acoustic Body"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // user presets (plain XML files in Documents/Acoustic Body/Presets)
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    // Snapshot of the parameters as the engine sees them (atomic reads; safe from any thread).
    acousticbody::Params readParams() const;

    // values for the editor (written on the audio thread)
    std::atomic<float> outLevel { 0.f }, micLevel1 { 0.f }, micLevel2 { 0.f };
    std::atomic<double> sampleRate { 44100.0 };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    acousticbody::Engine engine;
    juce::SmoothedValue<float> sOut;
    double sr = 44100;
    std::atomic<float> *pBody, *pM1Pos, *pM1Dist, *pM1Type, *pM2Pos, *pM2Dist, *pM2Type, *pSetup, *pBlend, *pWidth,
        *pBodyAmt, *pSize, *pRing, *pPiezo, *pDi, *pRoom, *pRoomSize, *pLowCut, *pAir, *pMix, *pOut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AcousticBodyProcessor)
};
