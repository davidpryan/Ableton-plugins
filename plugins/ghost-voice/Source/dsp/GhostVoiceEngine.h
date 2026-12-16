#pragma once
// Ghost Voice DSP engine. Plain C++17, no JUCE dependency, so it can be unit-tested offline.
//
// Signal flow
//   in (L+R mono) --> PitchTracker (YIN + pYIN-style candidate tracking)
//                 --> PsolaCore: analysis marks on glottal peaks, five synthesis voices
//                       voice 0 lead, 1 octave down, 2 octave up, 3 harmony 1, 4 harmony 2
//                       each grain is time-warped (formant + alpha), optionally doubled at
//                       half a period (harmonics) and panned into a stereo overlap-add bus
//                 --> Bend dispersion --> Drive (ADAA tanh) --> Low/High cut --> Reverb
//   [wave 2] Hyper chain (crush / shine / smash) sits after Drive; Riser sweeps pitch + swell on a trigger
//   wet/dry mix (dry delayed by the engine latency) --> output gain
//
// Latency is fixed per sample rate (getLatencySamples) so Live's delay compensation lines up.

#include <cstdint>
#include <memory>
#include <vector>

namespace gv::dsp
{
struct EngineParams
{
    int   mode = 0;              // 0 Transpose, 1 Quantize, 2 Robot, 3 MIDI, 4 Harmonizer
    float pitchSemis = 0.0f;     // -24..24 (already snapped if Pitch Snap is on)
    float formantSemis = 0.0f;   // -12..12
    bool  link = false;          // formant follows the applied pitch ratio
    int   key = 0;               // 0 = C
    int   scale = 0;             // index into scaleTable()
    float retuneMs = 20.0f;
    float glideMs = 0.0f;
    int   robotNote = 48;
    int   range = 1;             // 0 Low, 1 Mid, 2 High, 3 Wide
    float sensitivity = 0.5f;    // 0..1
    bool  midiLatch = false;

    float octDown = 0.0f, octUp = 0.0f;   // 0..1
    int   harm1 = 2, harm2 = 4;           // scale steps
    float harm1Level = 0.0f, harm2Level = 0.0f;
    float humanize = 0.3f, width = 0.6f;  // 0..1

    float alpha = 0.0f;          // -1..1
    float bend = 0.0f;           // 0..1
    float harmonics = 0.0f;      // -1..1
    bool  freeze = false;
    float freezeBeats = 1.0f;    // in quarter notes

    float drive = 0.0f;          // 0..1
    float lowCutHz = 20.0f, highCutHz = 20000.0f;
    float reverb = 0.0f, reverbSize = 0.5f;
    float mix = 1.0f;            // 0..1
    float outputDb = 0.0f;

    // --- wave 2: Harmonizer mode (mode 4)
    bool  harmLeadSnap = true;   // lead voice snaps to Key/Scale (Retune speed) like Quantize
    float harmFormantSemis = 0.0f; // formant offset applied to the two harmony voices only (-12..12)

    // --- wave 2: Hyper chain (all 0..1; 'hyper' is the master amount that scales the three stages)
    float hyper = 0.0f, hyperCrush = 0.5f, hyperShine = 0.5f, hyperSmash = 0.5f;

    // --- wave 2: Pitch riser. While riserOn is true the swell ramps 0 -> 1 over riserBeats.
    bool  riserOn = false;
    float riserBeats = 4.0f;     // length of the ramp in quarter notes
    float riserDepth = 12.0f;    // semitones reached at the top of the ramp (-24..24)
    float riserCurve = 0.0f;     // -1 (fast start) .. +1 (slow start, late jump)
    float riserSwell = 0.5f;     // 0..1 how far reverb, drive, hyper and harmonies open up at the top
};

struct EngineTelemetry
{
    float detectedHz = 0.0f;
    float targetHz = 0.0f;
    bool  voiced = false;
    int   midiNote = -1;
    bool  frozen = false;
    float riserPhase = 0.0f;   // 0..1 shaped riser position (for the UI)
};

class GhostVoiceEngine
{
public:
    GhostVoiceEngine();
    ~GhostVoiceEngine();

    // Allocates everything. Not real-time safe; call from prepareToPlay.
    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    static int latencySamplesFor (double sampleRate);
    int getLatencySamples() const;

    void setParams (const EngineParams& p);   // call once per block before process
    void setTempo (double bpm);               // host tempo, used by Freeze length

    // MIDI (call between process() sub-blocks for sample accuracy)
    void noteOn (int note, float velocity);
    void noteOff (int note);
    void allNotesOff();
    void pitchBend (float semitones);         // -2..2 typically

    // Process in place. right may equal nullptr for mono.
    void process (float* left, float* right, int numSamples);

    EngineTelemetry getTelemetry() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl;
};
} // namespace gv::dsp
