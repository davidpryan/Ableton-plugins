// Sample-accurate step sequencer: shuffle, flam and bar-quantised pattern changes. Pure C++, no allocation
// while running.
#pragma once
#include "Pattern.h"

namespace ks
{
struct Hit
{
    int offset;      // sample inside the block
    int channel;
    int velocity;    // 1..127
    int gate;        // length of the step in samples
};

struct SeqSettings
{
    double shuffle = 0.0;     // 0..1
    double flamMs = 25.0;
    double barQuarters = 4.0;
    int pattern = 0;          // requested pattern; takes over at the next bar
};

class Sequencer
{
public:
    static constexpr int kMaxPending = 1024;
    static constexpr int kMaxHits = 1024;

    void prepare(double sampleRate) { sr = sampleRate; stop(); }
    void stop();

    // Runs one block starting at song position `startQuarters`. Returns the number of hits written to `out`.
    int process(const Bank& bank, const SeqSettings&, double startQuarters, double bpm, int numSamples, Hit* out);

    bool isRunning() const { return running; }
    int playingPattern() const { return active; }
    int playingStep() const { return step; } // -1 when stopped

private:
    void seek(const Bank&, const SeqSettings&, double startQuarters);
    void push(long long time, int channel, int velocity, int gate);

    struct Pending { long long time; int channel, velocity, gate; };
    Pending pending[kMaxPending] {};
    int count = 0;

    double sr = 48000.0, expected = 0.0;
    long long now = 0, nextStep = 0;
    bool running = false;
    int active = 0, step = -1;
};
} // namespace ks
