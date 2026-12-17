#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Lyric.h"
#include "Presets.h"

class PadProcessor : public juce::AudioProcessor
{
public:
    PadProcessor();
    ~PadProcessor() override = default;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Lyric Pad"; }
    bool acceptsMidi() const override { return true; }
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
    int beatsPerBar() const;
    double phraseGap() const;
    double grid() const;                  // quantise grid in beats, 0 = off
    int rhymeMode() const;                // 0 perfect, 1 + near, 2 everything
    bool rankByFit() const;
    bool captureArmed() const;
    bool capturing() const { return capturingNow.load(); }

    void syncCapture();                   // pulls captured notes in; call from a timer
    void clearMelody();
    void setLyrics (const juce::String&);
    juce::String lyrics() const;
    void setMelody (std::vector<lp::Note>);
    std::vector<lp::Note> melody() const;
    void applyFactory (int index);

    // analysis (recomputed lazily when lyrics, melody or settings change)
    struct Analysis
    {
        std::vector<lp::Line> lines;
        std::vector<lp::LineReport> reports;
        std::vector<lp::Phrase> phrases;
        std::vector<lp::Note> notes;
        double score = 0;
    };
    const Analysis& analysis();
    void markDirty() { dirty = true; }

    // rhyme finder state
    int selectedLine = 0;                 // index into analysis().lines
    juce::String rhymeQuery;              // typed word; empty = last word of the selected line
    std::vector<lp::RhymeHit> rhymes;
    juce::String rhymeTarget;
    void refreshRhymes();
    void useRhyme (const juce::String& word);   // swaps it in as the last word of the selected line

    int currentPreset = 0;
    std::atomic<int> changeCounter { 0 };       // bumped whenever lyrics change from outside the text box (presets, state)

    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    static constexpr int MaxRec = 512;
    struct RecNote { std::atomic<int> pitch { 0 }; std::atomic<double> start { 0 }, len { -1 }; };
    std::array<RecNote, MaxRec> rec;
    std::array<int, 128> openIdx {};
    std::atomic<int> recCount { 0 }, session { 0 };
    std::atomic<bool> capturingNow { false };
    bool wasArmed = false, haveBase = false;
    double baseBeat = 0, lastPpq = -1, freeBeat = 0, sr = 44100;
    int lastSession = 0, lastSyncCount = -1;
    bool lastRunning = false;

    mutable juce::CriticalSection dataLock;
    juce::String lyricsText;
    std::vector<lp::Note> melodyNotes;
    bool dirty = true;
    Analysis cache;

    std::atomic<float>*pBpb, *pGap, *pGrid, *pRhyme, *pRank, *pCapture;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PadProcessor)
};
