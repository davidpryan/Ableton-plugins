#pragma once

#include "params/Parameters.h"
#include <juce_audio_basics/juce_audio_basics.h>
#include <array>

namespace tessera
{

/**
    Tempo-synced arpeggiator. Turns held notes into a pattern of note events.
    Works on MIDI before it reaches the voice engine.
*/
class Arpeggiator
{
public:
    struct Settings
    {
        bool enabled = false;
        ArpMode mode = ArpMode::Up;
        int division = 4;
        int octaves = 1;
        float gate = 0.6f;
        float swing = 0.0f;
        bool latch = false;
        int velocityMode = 0;   // 0 as played, 1 full, 2 accent pattern
        int patternLength = 16;
    };

    void prepare (double sampleRate);
    void reset();

    /** Reads `in`, writes the arpeggiated stream into `out` (non-note messages are passed through). */
    void process (const juce::MidiBuffer& in, juce::MidiBuffer& out, int numSamples, const Settings& s,
                  double bpm, bool hostPlaying, double ppqAtBlockStart);

    /** Step index currently playing (for the UI), -1 when idle. */
    std::atomic<int> currentStep { -1 };

private:
    void noteOnHeld (int note, int vel);
    void noteOffHeld (int note);
    int buildSequence (const Settings& s, std::array<int, 128>& seq, std::array<int, 128>& vel);
    void emitStep (juce::MidiBuffer& out, int samplePos, const Settings& s);
    void releaseCurrent (juce::MidiBuffer& out, int samplePos);

    double sr = 48000.0;
    struct Held { int note, vel, order; };
    std::array<Held, 64> held {};
    int numHeld = 0, orderCounter = 0;
    std::array<bool, 128> physicallyDown {};
    std::array<int, 16> playing {};      // currently sounding arp notes
    int numPlaying = 0;
    int stepIndex = 0;
    double samplesToNextStep = 0.0, samplesToNoteOff = -1.0;
    long long stepCounter = 0;
    bool wasEnabled = false;
    juce::Random random;
};

} // namespace tessera
