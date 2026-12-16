#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "EarGymEngine.h"
#include "Presets.h"

class EarGymProcessor : public juce::AudioProcessor
{
public:
    EarGymProcessor();
    ~EarGymProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Ear Gym"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override;
    int getCurrentProgram() override { return currentPreset; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- message-thread API used by the editor ----
    int exercise() const;
    int effectiveLevel() const;            // auto level (from progress) or the manual level
    bool autoLevel() const;
    void ensureQuestion();                 // makes a question if none matches the current exercise
    void newQuestion();                    // next question; plays it if Autoplay is on
    void playQuestion();                   // loop exercises: B (question); others: one-shot
    void playReference();                  // loop exercises: A (reference); others: root note / perfect timing
    void stopPlayback();
    bool submit (int answerValue);         // returns true if correct (ignored if already answered)
    void resetProgress();
    void applyFactory (int index);
    juce::String statusText;
    const eargym::Question& question() const { return q; }
    bool answered = false; int lastPicked = -1; bool lastCorrect = false; int loopState = 0;
    eargym::Trainer trainer;

    std::atomic<float> outLevel { 0.f };
    std::atomic<bool> enginePlaying { false };
    int currentPreset = 0;

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void send (int mode);
    void saveProgress();
    void loadProgress();
    static juce::File progressFile();

    eargym::Question q;
    eargym::Engine engine;

    struct Mailbox { eargym::Question q; int mode = 0; int seq = 0; };
    Mailbox box; juce::SpinLock boxLock; int audioSeq = 0;

    std::atomic<float>*pEx, *pLevel, *pAuto, *pSource, *pDir, *pVol, *pAutoplay;
    juce::SmoothedValue<float> sVol;
    double sr = 44100;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (EarGymProcessor)
};
