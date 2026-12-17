#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Engine/VaEngine.h"
#include "Presets.h"

class VaLeadProcessor : public juce::AudioProcessor, public juce::ChangeBroadcaster
{
public:
    VaLeadProcessor();
    ~VaLeadProcessor() override = default;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return (int) va::presets().size(); }
    int getCurrentProgram() override { return currentFactory; }
    void setCurrentProgram(int index) override { applyFactoryPreset(index); }
    const juce::String getProgramName(int index) override { return index >= 0 && index < getNumPrograms() ? juce::String(va::presets()[(size_t) index].name) : juce::String(); }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;

    // presets
    void applyFactoryPreset(int index);
    void applyValues(const std::vector<float>& values);
    static juce::File userPresetDirectory();
    juce::Array<juce::File> userPresetFiles() const;
    bool saveUserPreset(const juce::String& name);
    bool loadUserPreset(const juce::File& file);
    juce::String getPresetName() const { return presetName; }
    void setPresetName(const juce::String& n) { presetName = n; sendChangeMessage(); }

    // parameter access
    juce::AudioProcessorValueTreeState apvts;
    juce::RangedAudioParameter* paramFor(int index) const { return index >= 0 && index < va::kNumParams ? params[(size_t) index] : nullptr; }
    float getValue(int index) const { auto* p = rawValues[(size_t) index]; return p ? p->load() : va::paramDefs()[(size_t) index].def; }
    void setParamValue(int index, float realValue);

    va::VaEngine& getEngine() { return engine; }
    juce::MidiKeyboardState keyboardState;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void gatherParams();

    va::VaEngine engine;
    std::array<juce::RangedAudioParameter*, va::kNumParams> params {};
    std::array<std::atomic<float>*, va::kNumParams> rawValues {};
    std::vector<float> scratch = std::vector<float>(va::kNumParams);
    int currentFactory = 0;
    juce::String presetName { "Init" };
    juce::MidiBuffer midiScratch;
    std::vector<float> monoScratch;
    std::atomic<bool> pendingAllNotesOff { false };   // set by preset loads (message thread), handled in processBlock   // right-channel scratch for a mono output buffer, sized in prepareToPlay

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(VaLeadProcessor)
};
