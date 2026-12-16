#pragma once
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_audio_processors/juce_audio_processors.h>
#include "Core/Analyzer.h"
#include <deque>
#include <mutex>

namespace sc
{
/** A decoded reference track, resampled to the host rate and analysed. Immutable once published. */
struct ReferenceTrack : juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<ReferenceTrack>;
    juce::String name;
    juce::File file;
    double sampleRate = 48000;
    juce::AudioBuffer<float> audio;        // stereo, host rate
    Snapshot full;                         // whole-track analysis
    std::vector<float> thumbMin, thumbMax; // overview waveform (kThumbColumns each)
    static constexpr int kThumbColumns = 1600;

    double lengthSeconds() const { return audio.getNumSamples() / sampleRate; }
};

/**
    Four reference slots (A to D). Loading, resampling and analysis happen on a worker thread.
    The audio thread reads a slot with tryRenderLock() so it never waits on the worker.
*/
class ReferenceLibrary : private juce::Thread
{
public:
    static constexpr int kSlots = 4;
    static constexpr double kMaxSeconds = 15 * 60;

    ReferenceLibrary();
    ~ReferenceLibrary() override;

    void setSampleRate (double sr);                  // reloads tracks if the rate changed
    void load (int slot, const juce::File& file);
    void clear (int slot);

    ReferenceTrack::Ptr get (int slot) const;        // message thread
    juce::String getStatus (int slot) const;         // "", "Loading...", or an error
    bool isBusy (int slot) const;

    /** Loop region in seconds. end <= start means "whole track". Triggers a region analysis. */
    void setRegion (int slot, double startSec, double endSec);
    juce::Range<double> getRegion (int slot) const;  // always a valid range once a track is loaded
    bool getRegionSnapshot (int slot, Snapshot& out) const;
    /** Loudness used for level matching: the loop region if analysed, else the whole track. */
    float getMatchLufs (int slot) const noexcept { return matchLufs[(size_t) juce::jlimit (0, kSlots - 1, slot)].load(); }

    /** Bumped whenever anything visible changes, so editors can poll cheaply. */
    int getVersion() const noexcept { return version.load(); }

    // ---- audio thread
    juce::SpinLock renderLock;
    ReferenceTrack* trackForAudio (int slot) const noexcept { return audioSlots[(size_t) juce::jlimit (0, kSlots - 1, slot)]; }
    double regionStartSec (int slot) const noexcept { return regStart[(size_t) slot].load(); }
    double regionEndSec (int slot) const noexcept { return regEnd[(size_t) slot].load(); }

    // ---- state (file paths + regions; audio is reloaded from disk)
    juce::ValueTree toState() const;
    void fromState (const juce::ValueTree& v);

    static juce::String wildcard();

private:
    struct Job { enum Type { Load, Region } type; int slot; juce::File file; double start, end; int generation; };

    void run() override;
    void doLoad (const Job& j);
    void doRegion (const Job& j);
    void publish (int slot, ReferenceTrack::Ptr t);
    void push (Job j);

    juce::AudioFormatManager formats;
    mutable std::mutex mtx;                          // guards jobs, slots, status, region snapshots
    std::deque<Job> jobs;
    std::array<ReferenceTrack::Ptr, kSlots> slots;
    std::array<ReferenceTrack*, kSlots> audioSlots {};
    std::array<juce::String, kSlots> status;
    std::array<int, kSlots> busy {};
    std::array<int, kSlots> generation {};
    std::array<Snapshot, kSlots> regionSnap {};
    std::array<bool, kSlots> regionValid {};
    std::array<juce::Range<double>, kSlots> pendingRegion {};
    std::array<std::atomic<double>, kSlots> regStart {}, regEnd {};
    std::array<std::atomic<float>, kSlots> matchLufs {};
    std::vector<ReferenceTrack::Ptr> graveyard;      // released on the worker, never on the audio thread
    std::atomic<double> sampleRate { 48000.0 };
    std::atomic<int> version { 0 };
};
}
