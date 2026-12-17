#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Presets.h"
#include "Theory.h"
#include "Tone.h"
#include "Trainer.h"

class TutorProcessor : public juce::AudioProcessor
{
public:
    TutorProcessor();
    ~TutorProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Keys and Frets Tutor"; }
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

    // ---- message-thread API used by the editor ----
    int tab() const;
    bool quiz() const;
    int keyRoot() const;
    int scaleIndex() const;
    bool autoLevel() const;
    int effectiveLevel() const;
    kft::Opts opts() const;
    bool strictOctave() const;
    bool leftHanded() const;
    bool autoNext() const;
    bool flatsForDisplay() const;               // spelling preference for played notes (follows the question or the Explore key)
    void pump();                                // drains played notes: key finder, chord display, quiz judging
    void clearEvents();                         // drop notes queued while no editor was open
    void ensureQuestion();
    void newQuestion();
    void hear();                                // "Hear it": demo of the current question or scale
    void clickNote (int midi, int str = -1, int fret = -1);   // an on-screen key or fret was pressed
    void resetProgress();
    void applyFactory (int index);
    std::vector<int> heldNotes() const;
    juce::String answerText() const;

    juce::String statusText;
    int lastResult = 0;                         // 0 none, 1 right, 2 wrong
    int lastNote = -1;
    kft::Trainer trainer;
    kft::Question q;
    kft::KeyFinder keyFinder;
    int currentPreset = 0;
    std::atomic<float> outLevel { 0.f };

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void judge (int midi, int str, int fret);
    void sendDemo (const std::vector<int>& notes, int gapMs, int lenMs, bool chord);
    std::vector<int> scaleDemo (int root, int scale, bool octave) const;
    void saveProgress();
    void loadProgress();
    static juce::File progressFile();

    kft::Tone tone;
    struct Demo { int notes[kft::Tone::MaxEvents] {}; int count = 0, gapMs = 0, lenMs = 0; bool chord = false; int seq = 0; };
    Demo demo; juce::SpinLock demoLock; int audioSeq = 0;

    juce::AbstractFifo fifo { 256 };
    std::array<int, 256> fifoData {};
    std::atomic<uint64_t> heldLo { 0 }, heldHi { 0 };

    std::atomic<float>*pTab, *pMode, *pKey, *pScale, *pLevel, *pAuto, *pClef, *pDir, *pTuning, *pStrict, *pLefty, *pSound, *pVol, *pTempo, *pAutoNext;
    double sr = 44100;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TutorProcessor)
};
