// Sub Swell - processor: mono sub / 808 instrument with a built-in tempo-synced ducker.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "HostPrograms.h"
#include <array>
#include <atomic>
#include "Params.h"
#include "Engine/SubEngine.h"
#include "Presets.h"

class SubSwellProcessor : public juce::AudioProcessor, private juce::ValueTree::Listener {
public:
    SubSwellProcessor();
    ~SubSwellProcessor() override;

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Sub Swell"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 4.0; }
    int getNumPrograms() override { return programs.getNum(); }
    int getCurrentProgram() override { return programs.getCurrent(); }
    void setCurrentProgram (int i) override { programs.select (i); }
    const juce::String getProgramName (int i) override { return programs.getName (i); }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // ---- interface used by the editor (message thread) ----
    juce::UndoManager undo;                        // must precede apvts
    juce::AudioProcessorValueTreeState apvts;
    PresetManager presets;
    ss::SubEngine engine;

    // duck curve: the points of the active shape (custom points when the shape is "Custom")
    void getCurvePoints(float* pts9) const;
    void setCustomPoint(int index, float value);   // switches the shape to Custom
    void setShape(int shape);

    std::atomic<bool> hostPlaying { false };
    std::atomic<double> lastBpm { 120.0 };
    std::atomic<int> lastMidiNote { -1 };

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static juce::String stepId(int i) { return juce::String(ids::stepPrefix) + juce::String(i); }
    static juce::String seqId(const char* prefix, int i) { return juce::String(prefix) + juce::String(i); }
    static float seqGridBeats(int index);
    static const char* seqGridName(int index);
    static float gridBeats(int index);
    static const char* gridName(int index);

private:
    void valueTreePropertyChanged(juce::ValueTree&, const juce::Identifier&) override;
    void readCustomCurve();
    void fillParams(ss::Params&) const;
    void refreshTable();
    float raw(const char* id) const { return apvts.getRawParameterValue(id)->load(); }

    std::array<std::atomic<float>*, 16> stepPtr {};
    std::array<std::atomic<float>*, 16> sqOnPtr {}, sqNotePtr {}, sqSlidePtr {}, sqAccPtr {};
    std::array<std::atomic<float>, ss::kCurvePoints> custom {};
    std::array<float, ss::kCurvePoints> tablePts {};
    int tableShape = -1;
    double sampleRate = 44100.0;
    int lastNoteOnChan = 0;

    HostPrograms programs;   // last member: destroyed first


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SubSwellProcessor)
};
