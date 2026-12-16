#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "MotionEngine.h"
#include "Presets.h"

class MotionFxProcessor : public juce::AudioProcessor
{
public:
    MotionFxProcessor();
    ~MotionFxProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Motion FX"; }
    bool acceptsMidi() const override { return true; }   // note-ons can retrigger MIDI-triggered shaper lanes
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // drawn shapes (message thread); setShape also updates the audio thread's lookup table
    const motion::Shape& getShape (int lane) const { return shapes[(size_t) juce::jlimit (0, motion::kLanes - 1, lane)]; }
    void setShape (int lane, const motion::Shape&);
    std::atomic<int> shapeVersion { 0 };

    // user presets: XML files in Documents/Motion FX/Presets
    static juce::File userPresetDir();
    juce::StringArray listUserPresets() const;
    bool saveUserPreset (const juce::String& name);
    bool loadUserPreset (const juce::String& name);
    void applyFactory (int index);
    int currentPreset = 0;
    juce::String currentPresetName { "Init" };

    // for the UI
    std::atomic<float> outLevel { 0.f };
    std::atomic<double> hostBpm { 120.0 };
    motion::Engine engine;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::StringArray divisionNames();
    static juce::StringArray targetNames();
    static juce::StringArray glitchNames();

private:
    motion::Params readParams();
    void writeShapesToState (juce::ValueTree&) const;
    void readShapesFromState (const juce::ValueTree&);

    std::array<motion::Shape, motion::kLanes> shapes;
    std::vector<int> midiTrig;
    double sr = 44100.0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MotionFxProcessor)
};
