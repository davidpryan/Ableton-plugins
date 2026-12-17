#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <array>
#include "Engine/DreamEngine.h"
#include "Params.h"
#include "Presets.h"

class DreamPolyProcessor : public juce::AudioProcessor, private juce::Timer
{
public:
    DreamPolyProcessor();
    ~DreamPolyProcessor() override { stopTimer(); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Dream Poly"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    int getNumPrograms() override { return (int) dp::factoryPresets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // presets
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    bool deleteUserPreset (const juce::String& name);
    juce::String currentPresetName { "Warm Dream Pad" };

    // MIDI learn: UI sets learnIndex (index into getParameters()), next CC is bound to it.
    std::atomic<int> learnIndex { -1 };
    std::array<std::atomic<int>, 128> ccMap;      // CC -> parameter index, or -1
    std::atomic<int> lastLearnedCc { -1 };
    void clearCcMap();
    int ccForParameter (int paramIndex) const;

    // UI feedback
    std::atomic<float> outLevel { 0.f };
    std::atomic<int> voiceCount { 0 };
    juce::MidiKeyboardState keyboardState;
    static constexpr int kScopeSize = 1024;
    std::array<float, kScopeSize> scope {};
    std::atomic<int> scopeWrite { 0 };

    juce::AudioProcessorValueTreeState apvts;

private:
    void applyProgram (int index);
    // Message-thread side of MIDI learn and host program changes: the audio thread only writes
    // atomics, this timer turns them into parameter changes (setValueNotifyingHost must not run
    // on the audio thread - it calls listeners synchronously and fights host automation).
    void timerCallback() override;

    dream::Engine engine;
    dp::Raw raw;
    int currentProgram = 0;
    std::atomic<int> pendingProgram { -1 };
    std::unique_ptr<std::atomic<float>[]> ccPending;   // per parameter: latest CC value 0..1, or -1
    int numParams = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DreamPolyProcessor)
};
