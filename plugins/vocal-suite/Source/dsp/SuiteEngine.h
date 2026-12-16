#pragma once
// Vocal Suite DSP engine. Plain C++17, no JUCE, so it can be tested offline.
//
//   in --> input trim --> PitchEngine (auto-tune + 2 harmony voices)
//       --> low cut --> opto compressor --> de-esser --> warmth (tape) --> mud / presence / air EQ
//       --> doubler (2 drifting doubles) --> + ping-pong delay + plate reverb sends
//       --> output gain --> dry/wet mix (dry delayed by the pitch engine's latency)
//
// Latency is fixed per sample rate (getLatencySamples) so Live's delay compensation lines up.

#include <memory>
#include "PitchEngine.h"

namespace vs::dsp
{
struct SuiteParams
{
    // Tune
    bool  tuneOn = false;
    int   tuneMode = 0;          // 0 scale, 1 MIDI notes
    int   key = 0, scale = 1;    // scale index into scaleTable()
    float retuneMs = 25.0f;
    float tuneAmount = 1.0f;     // 0..1
    float flexCents = 0.0f;      // 0..50
    float formantSemis = 0.0f;
    int   range = 1;             // 0 low, 1 mid, 2 high, 3 wide
    float sensitivity = 0.5f;
    bool  midiLatch = false;

    // Halo: harmonies (pitch engine) and doubles
    int   harm1 = 2, harm2 = 4;
    float harm1Level = 0.0f, harm2Level = 0.0f;   // 0..1
    float humanize = 0.3f, width = 0.6f;          // 0..1
    float dbl = 0.0f, dblSpread = 0.7f, dblDrift = 0.4f;

    // Voice chain
    float inputDb = 0.0f;
    float lowCutHz = 80.0f;
    float comp = 0.4f;           // peak reduction 0..1
    bool  limitMode = false;
    float compGainDb = 0.0f;
    float deess = 0.3f, essHz = 7000.0f;
    float warmth = 0.25f;
    float mud = 0.0f, presence = 0.0f, air = 0.3f;   // 0..1

    // Space
    float delayMix = 0.0f;
    float delayBeats = 0.5f;     // note length in quarter notes
    float delayFeedback = 0.35f;
    float plate = 0.2f, decay = 0.5f, preDelayMs = 15.0f, duck = 0.3f;

    float mix = 1.0f;
    float outputDb = 0.0f;
};

struct SuiteTelemetry
{
    float detectedHz = 0.0f, targetHz = 0.0f;
    bool  voiced = false;
    float compGrDb = 0.0f, essGrDb = 0.0f;
};

class SuiteEngine
{
public:
    SuiteEngine();
    ~SuiteEngine();

    void prepare (double sampleRate, int maxBlockSize);   // not real-time safe
    void reset();

    static int latencySamplesFor (double sampleRate) { return PitchEngine::latencySamplesFor (sampleRate); }
    int getLatencySamples() const;

    void setParams (const SuiteParams&);   // once per block, before process
    void setTempo (double bpm);

    void noteOn (int note, float velocity);
    void noteOff (int note);
    void allNotesOff();
    void pitchBend (float semitones);

    // In place; right may be nullptr for mono (then the output is mono as well).
    void process (float* left, float* right, int numSamples);

    SuiteTelemetry getTelemetry() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace vs::dsp
