#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "EchoEngine.h"
#include "Presets.h"
#include <array>

class EchoLabProcessor : public juce::AudioProcessor
{
public:
    EchoLabProcessor();
    ~EchoLabProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Echo Lab"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override;
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // user presets: plain XML files in Documents/Echo Lab/Presets
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    // for the UI
    std::atomic<float> outLevel { 0.f }, inLevel { 0.f };
    std::atomic<int> gateStep { 0 };
    std::atomic<double> hostBpm { 120.0 };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static const juce::StringArray& noteNames();

private:
    echo::Params readParams();

    // Raw parameter pointers cached in the constructor: readParams() runs on the audio thread and
    // must not do string lookups or build juce::Strings (heap allocation) every block.
    static constexpr const char* kRawIds[] = { "age", "drive", "dubfreq", "dubres", "duck", "duckrel", "feedback", "freeze", "gate", "gateatk", "gatedepth", "gatediv", "gatelen", "gaterel", "gatetarget", "glitch", "head1", "head2", "head3", "highcut", "lowcut", "mix", "moddepth", "mode", "modrate", "note", "output", "pattern", "pitch", "random", "ratio", "reverse", "shift", "spaceverb", "style", "sync", "taps", "tapspread", "taptilt", "throw", "throwfb", "throwlen", "throwlevel", "throwonly", "time", "width" };
    static constexpr int kNumRaw = (int) (sizeof (kRawIds) / sizeof (kRawIds[0]));
    static constexpr bool sameId (const char* a, const char* b) { while (*a != 0 && *a == *b) { ++a; ++b; } return *a == *b; }
    static constexpr int rawIndex (const char* id) { for (int i = 0; i < kNumRaw; ++i) if (sameId (kRawIds[i], id)) return i; return -1; }
    template <int I> static constexpr size_t checkedIndex() { static_assert (I >= 0, "unknown parameter id"); return (size_t) I; }
    std::array<std::atomic<float>*, kNumRaw> raw {};
    std::array<std::atomic<float>*, 16> gateStepParams {};
    std::atomic<bool> resetRequested { false };
    echo::Engine engine;
    std::vector<float> scratchL, scratchR;
    double sr = 44100.0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EchoLabProcessor)
};
