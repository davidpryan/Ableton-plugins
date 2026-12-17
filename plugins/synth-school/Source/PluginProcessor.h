#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "SchoolEngine.h"
#include "Lessons.h"
#include "Challenges.h"
#include "Matcher.h"
#include "FactoryPresets.h"

class SynthSchoolProcessor : public juce::AudioProcessor
{
public:
    SynthSchoolProcessor();
    ~SynthSchoolProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Synth School"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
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
    void applyFactory (int index);
    void applyOverridesToParams (const ss::Overrides&);
    int currentPreset = -1;                       // -1: a user preset or an edited patch
    juce::String currentPresetName { "Init" };

    // school
    void readValues (float* v) const;             // all parameters in real units
    void updateLessonProgress();                  // marks lesson steps as done when their conditions are met
    int lessonDoneMask (int lesson) const { return lessonMask[(size_t) lesson].load(); }
    void resetLesson (int lesson);
    float bestScore (int challenge) const { return best[(size_t) challenge].load(); }
    ss::MatchResult checkChallenge (int challenge);   // renders and scores the current patch against the target (message thread)
    void auditionTarget (int challenge) { auditionReq = challenge + 1; }
    void auditionMine (int challenge) { auditionReq = -(challenge + 1); }
    std::atomic<int> lessonSelected { 0 }, tabSelected { 0 }, challengeSelected { 0 };

    juce::MidiKeyboardState keyboardState;       // the on-screen keys, so the standalone and quick tests can play it
    ss::Synth& engine() { return synth; }
    ss::Params readParams() const;
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void handleMidi (const juce::MidiMessage&);

    ss::Synth synth, targetSynth;
    double sr = 44100;
    std::array<std::atomic<float>*, ss::NumParams> ptr {};
    std::array<std::atomic<int>, 16> lessonMask {};
    std::array<std::atomic<float>, 32> best {};
    std::atomic<int> auditionReq { 0 };
    int targetNote = 60, targetLeft = 0, mineLeft = 0, mineNote = 60;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SynthSchoolProcessor)
};
