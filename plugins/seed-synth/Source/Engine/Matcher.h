// Seed Synth: sound matching. Give it a short recording; it grows patches with an
// evolutionary search (render, compare, breed the closest, repeat) until the synth
// sounds as close to the recording as it can get. Comparison uses a log-mel spectrogram
// (how the spectrum changes over time), the loudness envelope and the average spectrum.
#pragma once
#include "SynthEngine.h"
#include <vector>

namespace seed
{
constexpr double kMatchRate = 22050.0;

struct FeatureSet
{
    static constexpr int kBands = 32;
    int frames = 0;
    std::vector<float> mel;   // frames * kBands, dB relative to the loudest frame, clamped to [-70, 0]
    std::vector<float> env;   // frames, dB relative to the loudest frame
    std::vector<float> avg;   // kBands, average spectrum shape (dB, normalized)
};

class FeatureExtractor
{
public:
    static constexpr int kFft = 1024, kHop = 256;
    FeatureExtractor();
    FeatureSet compute(const float* x, int n) const;

private:
    std::vector<float> window, twRe, twIm;
    std::vector<int> bitrev;
    std::vector<std::vector<std::pair<int, float>>> bands; // per band: (bin, weight)
};

// 0 = identical. Typical "close" values are below about 0.12; unrelated sounds score 0.3+.
float featureDistance(const FeatureSet& target, const FeatureSet& candidate);
// Friendly percentage for the UI.
inline float similarityPercent(float distance) { return 100.0f * std::max(0.0f, std::min(1.0f, 1.0f - distance / 0.45f)); }

std::vector<float> resampleTo(const float* in, int n, double inRate, double outRate);
// MIDI note of a pitched sound (fractional), or -1 when there is no clear pitch.
float detectPitchMidi(const float* x, int n, double sampleRate);

struct MatchConfig
{
    int population = 24;
    int generations = 30;
    uint64_t randomSeed = 0xC0FFEEull;
    bool tonal = true;
    uint32_t lockMask = 0;
};

class Matcher
{
public:
    Matcher();

    // Mono audio at any sample rate. Returns false if the sound is silent or too short.
    bool setTarget(const float* mono, int n, double sampleRate, float maxSeconds = 2.0f);
    bool hasTarget() const { return targetFeat.frames > 0; }
    float getTargetNote() const { return targetNote; }
    bool isTargetPitched() const { return pitched; }
    float getTargetSeconds() const { return (float) renderSamples / (float) kMatchRate; }
    const std::vector<float>& getTargetAudio() const { return target; }

    // `start` is the current patch (locked genes keep its values); `extras` are extra
    // starting points (the factory presets).
    void start(const Genome& startPatch, const std::vector<Genome>& extras, const MatchConfig& cfg);
    // Runs one generation. Returns false when the search is finished.
    bool step();
    bool isRunning() const { return running; }
    float getProgress() const { return cfg.generations > 0 ? (float) gen / (float) cfg.generations : 1.0f; }
    int getGeneration() const { return gen; }

    const Genome& best() const { return pop.front().g; }
    float bestDistance() const { return pop.empty() ? 1.0f : pop.front().dist; }
    // The best patches that differ from each other (for the garden's branches).
    std::vector<Genome> topDiverse(int k) const;

    float evaluate(const Genome& g);
    int getEvaluations() const { return evaluations; }

private:
    struct Member { Genome g; float dist; };
    Genome randomGenome();
    Genome breed(const Genome& a, const Genome& b, float sigma);
    const Member& tournament();
    void sortPop();

    SynthEngine engine;
    FeatureExtractor fx;
    std::vector<float> target, scratch;
    FeatureSet targetFeat;
    float targetNote = 60.0f;
    bool pitched = false;
    int renderSamples = 0, holdSamples = 0;

    MatchConfig cfg;
    Genome anchor {};
    std::vector<Member> pop;
    Rng rng;
    int gen = 0, evaluations = 0;
    bool running = false;
};
} // namespace seed
