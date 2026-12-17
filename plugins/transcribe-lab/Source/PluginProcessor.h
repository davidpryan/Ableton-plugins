#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine/Analysis.h"
#include "Engine/Dsp.h"
#include "Engine/Pitch.h"
#include "Engine/Player.h"
#include "Presets.h"

// One piece of audio to transcribe: a capture from the track or a loaded file.
struct Clip
{
    juce::AudioBuffer<float> audio;           // 2 channels
    std::atomic<int> length { 0 };
    double rate = 44100;
    juce::String name;
    juce::File file;                          // where it lives on disk (loaded file or saved capture)
    std::vector<float> peaks;                 // min/max pairs per PeakBlock samples, for drawing
    static constexpr int PeakBlock = 256;
    double seconds() const { return length.load() / rate; }
    void computePeaks (int from = 0);
};

class TranscribeProcessor : public juce::AudioProcessor, private juce::Thread, private juce::AsyncUpdater
{
public:
    TranscribeProcessor();
    ~TranscribeProcessor() override;

    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Transcribe Lab"; }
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

    // ---- message-thread API ----
    bool loadFile (const juce::File&, juce::String& error);
    void loadAudio (const juce::AudioBuffer<float>&, double rate, const juce::String& name);   // takes a copy
    void startRecording();
    void stopRecording();
    bool isRecording() const { return recording.load(); }
    void play();
    void pause();
    void togglePlay() { if (isPlaying()) pause(); else play(); }
    void seekSeconds (double t);
    void stopToStart();
    bool isPlaying() const { return playing.load(); }
    double playheadSeconds() const { return playhead.load(); }

    void setLoopRange (double a, double b);            // seconds; snaps per the Snap setting
    void setLoopPoint (bool isA, double t);
    void loopBars (int bars);                          // from the bar under the playhead
    void scaleLoop (double factor);                    // 0.5 halves, 2 doubles
    void clearLoop();
    double loopA() const { return loopStart.load(); }
    double loopB() const { return loopEnd.load(); }
    bool loopEnabled() const;
    void setLoopEnabled (bool);
    double snapTime (double t, bool roundUp = false) const;

    std::shared_ptr<Clip> getClip() const;
    std::shared_ptr<const tl::Analysis> getAnalysis() const;
    int analysisVersion() const { return analysisCount.load(); }
    float analysisProgress() const { return progress.load(); }
    bool analysing() const { return busy.load(); }
    int clipVersion() const { return clipCount.load(); }
    double bpmScale() const { return tempoScale.load(); }
    void setBpmScale (double s);                        // 0.5 / 1 / 2: halves or doubles the beat grid
    double displayBpm() const;
    float effectiveSpeed() const { return effSpeed.load(); }
    float pitchSemitones() const;                       // total pitch shift including fine and A440
    int loopsPlayed() const { return loopCount.load(); }
    float inputLevel() const { return inLevel.load(); }
    float outputLevel() const { return outLevel.load(); }

    // Live readouts of what is coming out of the player (or the input when stopped).
    void readRecent (float* dest, int n) const;
    void applyFactory (int index);
    static juce::File captureFolder();

    juce::String statusText;
    int currentPreset = 0;
    juce::AudioProcessorValueTreeState apvts;
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

private:
    void run() override;                                // analysis thread
    void handleAsyncUpdate() override;                  // the audio thread asked to stop recording
    void setClip (std::shared_ptr<Clip>, bool analyseIt);
    void updateFocus (int mode);
    void resetRamp();

    juce::AudioFormatManager formats;
    std::shared_ptr<Clip> clip, pendingAnalyse;
    juce::SpinLock clipLock, analysisLock;
    juce::CriticalSection jobLock;
    std::shared_ptr<const tl::Analysis> analysis;
    std::atomic<int> analysisCount { 0 }, clipCount { 0 }, loopCount { 0 };
    std::atomic<float> progress { 0 }, effSpeed { 1 }, inLevel { 0 }, outLevel { 0 };
    std::atomic<bool> stopRequest { false }, wroteWhileHostPlaying { false };
    std::atomic<float> tuningCents { 0 };
    std::shared_ptr<const tl::Analysis> baseAnalysis;
    Clip* playerClip = nullptr; int playerClipVersion = -1;
    std::atomic<bool> busy { false }, cancelJob { false }, recording { false }, playing { false }, saveCapture { false };
    std::atomic<double> playhead { 0 }, loopStart { 0 }, loopEnd { 0 }, tempoScale { 1 };
    std::atomic<double> seekTarget { -1 };
    std::atomic<int> startRequest { 0 };
    int startSeen = 0;

    tl::Player player;
    std::array<std::array<tl::Biquad, 2>, 2> focusFilters;
    int focusMode = -1;
    double sr = 44100;
    int lastLoops = 0, rampBase = 0;
    bool wasHostPlaying = false;
    float lastRampSig = -1;
    juce::AudioBuffer<float> work;
    double clickPhase = 0, clickFreq = 1000; int clickLeft = 0;

    static constexpr int RecentSize = 8192;
    std::array<float, RecentSize> recent {};
    std::atomic<int> recentPos { 0 };

    std::atomic<float>*pSpeed, *pPitch, *pFine, *pA440, *pFocus, *pLoop, *pSnap, *pRamp, *pRampStep, *pRampTarget, *pClick, *pClickVol,
                      *pVolume, *pMute, *pFollow;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TranscribeProcessor)
};
