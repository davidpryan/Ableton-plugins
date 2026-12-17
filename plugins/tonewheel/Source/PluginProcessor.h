#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "TonewheelEngine.h"
#include "FactoryPresets.h"

class TonewheelProcessor : public juce::AudioProcessor
{
public:
    TonewheelProcessor();
    ~TonewheelProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Tonewheel"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 1.0; }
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

    float outLevel() const { return organ.outPeak.load(); }
    float hornPhase() const { return organ.hornPhase.load(); }
    float drumPhase() const { return organ.drumPhase.load(); }
    float hornHz() const { return organ.hornHz.load(); }

    tw::Params readParams() const;
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void handleMidi (const juce::MidiMessage&);

    tw::Organ organ;
    double sr = 44100;
    std::atomic<float>* pDraw[tw::NumDrawbars] {};
    std::atomic<float> *pPerc, *pPercDecay, *pPercVol, *pVib, *pClick, *pDrive, *pRotary, *pSpeed,
                       *pHorn, *pDrum, *pWidth, *pRotMix, *pOut;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TonewheelProcessor)
};
