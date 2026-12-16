#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "params/Parameters.h"
#include "dsp/SynthEngine.h"
#include "presets/PresetManager.h"

namespace tessera
{

/**
    Tessera: wavetable synthesizer.

    Threading: everything in "message thread API" must be called from the message thread.
    The audio thread only touches the engine through lock-free snapshots.
*/
class TesseraProcessor : public juce::AudioProcessor,
                         private juce::Timer
{
public:
    TesseraProcessor();
    ~TesseraProcessor() override;

    // ---- AudioProcessor ----
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Tessera"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // ---- message thread API ----
    juce::AudioProcessorValueTreeState& getAPVTS() noexcept { return apvts; }
    const ParamCache& getParams() const noexcept { return cache; }
    ModMatrix& getModMatrix() noexcept { return modMatrix; }
    LfoShapeBank& getLfoShapes() noexcept { return lfoShapes; }
    FxRack& getFxRack() noexcept { return fxRack; }
    SynthEngine& getEngine() noexcept { return engine; }
    PresetManager& getPresetManager() noexcept { return presetManager; }
    juce::UndoManager& getUndoManager() noexcept { return undoManager; }
    juce::MidiKeyboardState& getKeyboardState() noexcept { return keyboardState; }

    WavetableSlot& getWavetableSlot (int osc) noexcept { return wavetableSlots[(size_t) juce::jlimit (0, kNumOscs - 1, osc)]; }
    SampleSlot& getSampleSlot (int osc) noexcept { return sampleSlots[(size_t) juce::jlimit (0, kNumOscs - 1, osc)]; }

    void loadFactoryWavetable (int osc, int factoryIndex);
    void loadFactoryWavetable (int osc, const juce::String& name);
    bool loadWavetableFile (int osc, const juce::File& file, int cycleLength = 0);
    bool setWavetableFromFormula (int osc, const juce::String& formula, int numFrames, juce::String& error);
    void setWavetable (int osc, std::unique_ptr<WavetableData> table);
    bool loadSampleFile (int osc, const juce::File& file);
    void loadBuiltInSample (int osc);

    juce::String getMacroName (int i) const { return macroNames[(size_t) juce::jlimit (0, kNumMacros - 1, i)]; }
    void setMacroName (int i, const juce::String& n) { macroNames[(size_t) juce::jlimit (0, kNumMacros - 1, i)] = n; ++macroNamesVersion; }
    std::atomic<int> macroNamesVersion { 0 };

    /** Full state (parameters + matrix + shapes + tables + fx order + metadata). */
    juce::ValueTree getStateTree() const;
    void setStateTree (const juce::ValueTree& state);
    /** Set one parameter to a plain value and notify the host. */
    void setParameterPlain (PID p, float plainValue);

    /** Editor size (scaled), remembered in the state. */
    int editorWidth = 0, editorHeight = 0;

    static juce::ValueTree createInitState();

    /** Thread-safe: queue a MIDI message (CC, pitch bend...) from the editor; delivered at the next audio block. */
    void addUiMidiMessage (const juce::MidiMessage& m);

private:
    void timerCallback() override;
    void updateHostInfo (HostInfo& info);

    juce::UndoManager undoManager;
    juce::AudioProcessorValueTreeState apvts;
    ParamCache cache;
    ModMatrix modMatrix;
    LfoShapeBank lfoShapes;
    std::array<WavetableSlot, kNumOscs> wavetableSlots;
    std::array<SampleSlot, kNumOscs> sampleSlots;
    FxRack fxRack;
    SynthEngine engine;
    PresetManager presetManager;
    juce::MidiKeyboardState keyboardState;
    std::array<juce::String, kNumMacros> macroNames;

    static constexpr int kUiMidiFifoSize = 256;
    juce::AbstractFifo uiMidiFifo { kUiMidiFifoSize };
    std::array<juce::uint32, kUiMidiFifoSize> uiMidiData {};

    double lastPpq = 0.0;
    int lastLatency = -1;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TesseraProcessor)
};

} // namespace tessera
