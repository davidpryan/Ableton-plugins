// Transcribe Lab - offline analysis of a clip: tempo and beats, tuning, key, chords (JUCE-free).
#pragma once
#include "Theory.h"
#include <array>
#include <atomic>
#include <vector>

namespace tl
{
struct ChordEvent { double start = 0, end = 0; int root = -1, type = 0, bass = -1; float score = 0; };

struct Analysis
{
    bool valid = false;
    double duration = 0;                       // seconds
    double bpm = 0;                            // 0 = no steady beat found
    std::vector<double> beats;                 // seconds
    int beatsPerBar = 4, downbeat = 0;         // beats[downbeat] is the first bar line
    float tuningCents = 0;                     // offset from A = 440 Hz
    KeyGuess key;
    std::vector<ChordEvent> chords;
    double frameHop = 0;                       // seconds between chroma frames
    std::vector<std::array<float, 12>> chroma; // per frame, for key-in-a-region

    double referenceA() const { return 440.0 * std::pow (2.0, tuningCents / 1200.0); }
    int chordIndexAt (double t) const;
    int beatIndexAt (double t) const;          // last beat at or before t (-1 before the first)
    bool isDownbeat (int beatIndex) const { return beatIndex >= 0 && ((beatIndex - downbeat) % beatsPerBar + beatsPerBar) % beatsPerBar == 0; }
    double barStartAtOrBefore (double t) const;
    KeyGuess keyInRange (double t0, double t1) const;    // chroma and chords inside [t0, t1]
};

// mono: the clip summed to mono. progress (0..1) and cancel may be null.
Analysis analyse (const float* mono, int n, double sampleRate, const std::atomic<bool>* cancel = nullptr, std::atomic<float>* progress = nullptr);

// Tempo from an onset-strength envelope sampled at framesPerSecond (exposed for tests).
double estimateTempo (const std::vector<float>& onsetEnv, double framesPerSecond);
} // namespace tl
