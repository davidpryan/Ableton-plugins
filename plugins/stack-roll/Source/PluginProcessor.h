#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include "Engine/SeqEngine.h"

class StackRollProcessor : public juce::AudioProcessor,
                           private juce::AudioProcessorValueTreeState::Listener
{
public:
    StackRollProcessor();
    ~StackRollProcessor() override { apvts.removeParameterListener ("bars", this); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override { return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo(); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Stack Roll"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // ---- shared with the editor (message thread) ----
    juce::AudioProcessorValueTreeState apvts;

    // Edit the pattern under the lock. The audio thread try-locks, so an edit never blocks audio.
    template <typename Fn> void editPattern (Fn&& fn)
    {
        const juce::SpinLock::ScopedLockType sl (patternLock);
        fn (pattern);
    }
    stackroll::Pattern getPatternCopy() const
    {
        const juce::SpinLock::ScopedLockType sl (patternLock);
        return pattern;
    }

    int getLaneBase (int track) const { return laneBase[(size_t) track].load(); }
    void setLaneBase (int track, int base) { laneBase[(size_t) track].store (juce::jlimit (0, 108, base)); }

    void auditionNote (int track, int pitch) { pendingAudition.store (track * 128 + pitch); }

    std::atomic<double> playheadPpq { -1.0 };   // < 0 when stopped
    std::atomic<bool> internalPlay { false };   // standalone transport

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    static int barsFromChoice (int c) { static const int b[] = { 1, 2, 4, 8 }; return b[juce::jlimit (0, 3, c)]; }
    static int gridTicksFromChoice (int c) { static const int g[] = { 24, 12, 6, 3 }; return g[juce::jlimit (0, 3, c)]; }

private:
    void parameterChanged (const juce::String&, float) override;
    void renderPreview (juce::AudioBuffer<float>&, const juce::MidiBuffer&);

    mutable juce::SpinLock patternLock;
    stackroll::Pattern pattern;
    stackroll::SeqEngine engine;
    std::vector<stackroll::MidiEv> events;
    std::atomic<float> *pTracks = nullptr, *pPreview = nullptr, *pBpm = nullptr;
    std::array<std::atomic<float>*, stackroll::kMaxTracks> pSolo {}, pMute {};
    std::array<std::atomic<int>, stackroll::kMaxTracks> laneBase;

    std::atomic<int> pendingAudition { -1 };
    int auditionOffCountdown = -1, auditionChannel = 1, auditionNote_ = 60;

    double sr = 44100.0, internalPpq = 0.0;

    struct Voice { bool active = false, released = false; int ch = 1, note = 60; float phase = 0, env = 0, freq = 0, noise = 0; };
    std::array<Voice, 32> voices;
    juce::Random rng;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (StackRollProcessor)
};
