// Vocal Coach - the audio-side coach: pitch tracking, the exercise sequencer, scoring, the range finder and
// the mic-technique monitor, glued together. JUCE-free; PluginProcessor is a thin wrapper around it.
#pragma once
#include <mutex>
#include "CoachEngine.h"

namespace vc {

enum class Mode : int { Exercise = 0, Follow = 1, Free = 2 };

struct CoachParams {
    Mode mode = Mode::Exercise;
    int exercise = 0;
    int root = 55;              // MIDI note of the exercise's root / the key's tonic
    float bpm = 80.f;
    float toleranceCents = 35.f;
    bool octaveTolerant = true;
    bool guideOn = true;
    float guideGainDb = -10.f;
    bool loop = false;
    int range = PitchTracker::Mid;
    float gateDb = -50.f;
};

class CoachCore {
public:
    static constexpr int HistN = 600;           // 20 ms per point = 12 seconds
    static constexpr float GraceSec = 0.15f;    // each new note gets a moment to be found before it is scored

    // ---- live state, read by the editor
    std::atomic<float> sungMidi { 0.f };        // 0 when no pitch is detected
    std::atomic<float> targetMidi { -1.f };
    std::atomic<float> cents { 0.f };           // signed error vs the target (or vs the nearest note in Free mode)
    std::atomic<int> phase { 0 };               // Sequencer::Phase
    std::atomic<int> step { -1 };
    std::atomic<float> progress { 0.f };
    std::atomic<int> countIn { 0 };
    std::atomic<float> accuracy { 0.f }, bias { 0.f }, wobble { 0.f }, voicedFrac { 0.f };
    std::atomic<int> scoredFrames { 0 };
    std::atomic<int> finishedRuns { 0 };        // increments when a run ends, so the editor can pick up the result
    std::atomic<int> rangeLow { 0 }, rangeHigh { 0 }, comfLow { 0 }, comfHigh { 0 }, voiceType { -1 };
    std::atomic<int> histHead { 0 };
    std::array<std::atomic<float>, HistN> histSung, histTarget;
    TechniqueMonitor tech;

    CoachCore() { for (auto& a : histSung) a.store(0.f); for (auto& a : histTarget) a.store(-1.f); }

    void prepare(double sampleRate)
    {
        sr_ = sampleRate > 0 ? sampleRate : 44100.0;
        tracker_.prepare(sr_);
        seq_.prepare(sr_); tech.prepare(sr_); guide_.prepare(sr_);
        frames_.reserve(256);
        resetLive();
    }

    void setParams(const CoachParams& p)
    {
        if (p.range != params_.range || !tracker_ready_) { tracker_.setRange(p.range); tracker_ready_ = true; }
        tracker_.setGateDb(p.gateDb);
        if (p.mode != params_.mode) { scorer_.reset(); publishScore(); seq_.stop(); }
        params_ = p;
        params_.exercise = std::clamp(p.exercise, 0, numExercises() - 1);
    }
    const CoachParams& params() const { return params_; }

    // Commands (audio thread or any thread; applied at the start of the next process call).
    void requestStart() { reqStart_.store(true); }
    void requestStop() { reqStop_.store(true); }
    void requestResetRange() { reqResetRange_.store(true); }
    void requestResetScore() { reqResetScore_.store(true); }

    void noteOn(int note) { followNote_ = note; followAge_ = 0; followHeld_ = true; }
    void noteOff(int note) { if (note < 0 || note == followNote_) followHeld_ = false; }   // < 0 = all notes off

    // Replaces the measured range (restoring saved progress). Safe to call from any thread.
    void loadRange(const std::string& text)
    {
        RangeFinder r; r.fromString(text);
        std::lock_guard<std::mutex> g(pendingLock_);
        pendingRange_ = r; hasPending_.store(true);
    }
    std::string rangeText() const { std::lock_guard<std::mutex> g(pendingLock_); return publishedRangeText_; }
    const Scorer& scorer() const { return scorer_; }
    const Sequencer& sequencer() const { return seq_; }
    ScoreSummary lastRun() const { return lastRun_; }

    // in: mono mic samples (already trimmed). guideOut: mono guide tone + count-in clicks (always written).
    void process(const float* in, float* guideOut, int n)
    {
        applyCommands();
        for (int off = 0; off < n; off += Chunk) {
            const int cn = std::min(Chunk, n - off);
            processChunk(in + off, guideOut + off, cn);
        }
    }

private:
    static constexpr int Chunk = 512;

    void resetLive()
    {
        sungMidi.store(0.f); targetMidi.store(-1.f); cents.store(0.f);
        phase.store(0); step.store(-1); progress.store(0.f); countIn.store(0);
        voiced_ = false; f0_ = 0.f; histAcc_ = 0.f; guide_.reset();
    }

    void applyCommands()
    {
        if (hasPending_.load() && pendingLock_.try_lock()) {
            range_ = pendingRange_; hasPending_.store(false); pendingLock_.unlock(); publishRange();
        }
        if (reqResetRange_.exchange(false)) { range_.reset(); publishRange(); }
        if (reqResetScore_.exchange(false)) { scorer_.reset(); publishScore(); }
        if (reqStop_.exchange(false)) { seq_.stop(); phase.store(0); step.store(-1); }
        if (reqStart_.exchange(false)) {
            if (params_.mode == Mode::Exercise) {
                scorer_.reset(); publishScore();
                seq_.start(&exercises()[(size_t) params_.exercise], params_.bpm, params_.loop);
            } else {
                scorer_.reset(); publishScore();
            }
        }
    }

    void processChunk(const float* in, float* out, int n)
    {
        frames_.clear();
        tracker_.process(in, n, frames_);
        tech.process(in, n, voiced_, f0_);
        size_t fi = 0;
        const float guideGain = dbToGain(params_.guideGainDb);
        for (int i = 0; i < n; ++i) {
            if (params_.mode == Mode::Exercise) {
                if (seq_.tick()) guide_.click();
            }
            if (followHeld_) ++followAge_;
            float target = -1.f;
            if (params_.mode == Mode::Exercise && seq_.targetActive())
                target = (float) (params_.root + seq_.targetSemi());
            else if (params_.mode == Mode::Follow && followHeld_)
                target = (float) followNote_;
            curTarget_ = target;
            guide_.setTarget(params_.guideOn ? target : -1.f);
            const float g = guide_.tick();
            out[i] = g * guideGain;
            while (fi < frames_.size() && frames_[fi].offset <= i) handleFrame(frames_[fi++]);
        }
        while (fi < frames_.size()) handleFrame(frames_[fi++]);

        phase.store((int) seq_.phase());
        step.store(seq_.step());
        progress.store(seq_.progress());
        countIn.store(seq_.countInBeatsLeft());
        if (params_.mode == Mode::Exercise && seq_.consumeFinished()) {
            lastRun_ = scorer_.summary();
            finishedRuns.fetch_add(1);
            publishScore();
        }
    }

    void handleFrame(const PitchTracker::Frame& f)
    {
        const float dt = (float) tracker_.frameSeconds();
        voiced_ = f.voiced; f0_ = f.voiced ? midiToFreq(f.midi) : 0.f;
        range_.feed(f.voiced, f.midi, dt);
        const float target = curTarget_;
        sungMidi.store(f.voiced ? f.midi : 0.f);
        targetMidi.store(target);

        float c = 0.f;
        if (params_.mode == Mode::Free) {
            if (f.voiced) c = (f.midi - std::round(f.midi)) * 100.f;
        } else if (target >= 0.f && f.voiced) {
            c = pitchError(f.midi, target, params_.octaveTolerant) * 100.f;
        }
        cents.store(c);

        if (params_.mode != Mode::Free && target >= 0.f) {
            const float age = params_.mode == Mode::Exercise ? seq_.stepAgeSec() : (float) (followAge_ / sr_);
            if (age >= GraceSec) scorer_.add(params_.mode == Mode::Exercise ? seq_.step() : followNote_ % Scorer::MaxSteps,
                                             f.voiced, c, params_.toleranceCents);
        }

        histAcc_ += dt;
        if (histAcc_ >= 0.02f) {
            histAcc_ -= 0.02f;
            const int h = histHead.load();
            histSung[(size_t) h].store(f.voiced ? f.midi : 0.f);
            histTarget[(size_t) h].store(target);
            histHead.store((h + 1) % HistN);
        }
        publishAcc_ += dt;
        if (publishAcc_ >= 0.25f) { publishAcc_ = 0.f; publishScore(); publishRange(); }
    }

    void publishScore()
    {
        const auto s = scorer_.summary();
        accuracy.store(s.accuracy); bias.store(s.biasCents); wobble.store(s.wobbleCents);
        voicedFrac.store(s.voicedFrac); scoredFrames.store(s.frames);
    }
    void publishRange()
    {
        const auto r = range_.info();
        rangeLow.store(r.valid ? r.low : 0); rangeHigh.store(r.valid ? r.high : 0);
        comfLow.store(r.valid ? r.comfLow : 0); comfHigh.store(r.valid ? r.comfHigh : 0);
        voiceType.store(r.valid ? r.voice : -1);
        if (pendingLock_.try_lock()) { publishedRangeText_ = range_.toString(); pendingLock_.unlock(); }
    }

    double sr_ = 44100.0;
    CoachParams params_;
    bool tracker_ready_ = false;
    PitchTracker tracker_;
    std::vector<PitchTracker::Frame> frames_;
    Sequencer seq_;
    Scorer scorer_;
    RangeFinder range_, pendingRange_;
    mutable std::mutex pendingLock_;
    std::atomic<bool> hasPending_ { false };
    std::string publishedRangeText_;
    GuideSynth guide_;
    ScoreSummary lastRun_;
    bool voiced_ = false; float f0_ = 0.f;
    float curTarget_ = -1.f, histAcc_ = 0.f, publishAcc_ = 0.f;
    int followNote_ = 60; long followAge_ = 0; bool followHeld_ = false;
    std::atomic<bool> reqStart_ { false }, reqStop_ { false }, reqResetRange_ { false }, reqResetScore_ { false };
};

} // namespace vc
