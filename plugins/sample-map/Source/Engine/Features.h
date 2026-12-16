#pragma once
// Audio feature extraction for one-shots: what the sound map is built from.
#include "Sample.h"
#include <array>

namespace sm
{
constexpr int kNumBands = 12;   // log-spaced spectral bands, 40 Hz to 16 kHz
constexpr int kFeatureDims = 10 + kNumBands;

struct Features
{
    float peak = 0, rms = 0;          // linear
    float attack = 0;                 // s, start to envelope peak
    float decay = 0;                  // s, peak to -20 dB
    float length = 0;                 // s, start to -40 dB (the audible length)
    float centroid = 0;               // Hz
    float spread = 0;                 // Hz
    float flatness = 0;               // 0 (tonal) .. 1 (noise)
    float rolloff = 0;                // Hz, 85 % energy point
    float zcr = 0;                    // zero crossings per second
    float low = 0, lowMid = 0, mid = 0, high = 0; // energy ratios: <150, 150-800, 800-4k, >4k Hz
    float dominant = 0;               // Hz, strongest spectral peak below 1 kHz
    int onsets = 0;                   // envelope peaks in the first 60 ms (claps have several)
    std::array<float, kNumBands> bands {}; // band energy, dB relative to the loudest band
    bool valid = false;

    // Vector used for the map and for similarity search (before normalisation).
    std::array<float, kFeatureDims> vector() const;
};

// Analyses up to the first maxSeconds of a mono signal.
Features analyse(const float* mono, int numSamples, double sampleRate, double maxSeconds = 3.0);
Features analyse(const SampleData& s, double maxSeconds = 3.0);
} // namespace sm
