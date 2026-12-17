#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "FormantShifter.h"
#include "FdnReverb.h"
#include "FactoryPresets.h"

class FormantSpaceProcessor : public juce::AudioProcessor
{
public:
    FormantSpaceProcessor();
    ~FormantSpaceProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Formant Space"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 20.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // user presets (plain XML files in Documents/Formant Space/Presets)
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    // meter for the UI
    std::atomic<float> outLevel { 0.f }, reverbLevel { 0.f };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    FormantShifter shifter[2];
    FdnReverb reverb;
    struct Biquad {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void reset() { z1 = z2 = 0; }
        void setHighPass (double sr, float fc, float q)
        {
            const float w = 2.f * juce::MathConstants<float>::pi * fc / (float) sr, c = std::cos (w), al = std::sin (w) / (2.f * q), a0 = 1.f + al;
            b0 = (1.f + c) * 0.5f / a0; b1 = -(1.f + c) / a0; b2 = b0; a1 = -2.f * c / a0; a2 = (1.f - al) / a0;
        }
        float process (float x) { float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    } hp[2];
    juce::SmoothedValue<float> sFormant, sMix, sOut, sWidth;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> sLow { 150.f };
    double sr = 44100;
    std::atomic<float>*pFormant, *pDepth, *pSize, *pDecay, *pDamp, *pPre, *pLow, *pMix, *pWidth, *pOut, *pLink;
    float lastSize = -1, lastDecay = -1, lastDamp = -1, lastPre = -1, lastLow = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (FormantSpaceProcessor)
};
