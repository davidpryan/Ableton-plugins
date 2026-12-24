#pragma once
// The internal carrier synth: up to 8 notes, each a stack of up to 3 pitch layers x 8 unison
// oscillators (band-limited saw / square / buzz / hybrid) with choir-style vibrato and drift,
// spread across the stereo field. Played from MIDI or driven by the voice tracker (Follow).

#include "Dsp.h"
#include <array>

namespace vm::dsp
{
struct CarrierSettings
{
    int wave = 0;            // 0 saw, 1 square, 2 buzz, 3 hybrid
    int unison = 2;          // 1..8
    float detuneCents = 12;
    int octave = 0;          // -2..2
    float glideMs = 0;
    float attackMs = 8, releaseMs = 180;
    float noise = 0.05f;
    int stack = 0;           // see kStackNames
    float stackLevel = 0.6f;
    float vibrato = 0.15f;   // 0..1
    float width = 0.6f;      // 0..1
};

class CarrierSynth
{
public:
    static constexpr int kMaxVoices = 8, kMaxUnison = 8, kMaxLayers = 3, kControlRate = 16;

    void prepare (double sampleRate);
    void reset();
    void setSettings (const CarrierSettings& s);

    void noteOn (int note, float velocity01);
    void noteOff (int note);
    void allNotesOff();
    void setPitchBend (float semitones) { bendSemis = semitones; }

    // Follow mode: notes are MIDI pitches (fractional allowed); gate false releases everything.
    void setFollow (const float* notes, int count, bool gate);

    // Adds into L/R (does not clear). level receives the summed envelope level (0..1) per sample.
    void render (float* left, float* right, float* level, int numSamples);

    int activeVoiceCount() const;
    // Fills up to maxOut held/sounding note numbers; returns count.
    int soundingNotes (int* out, int maxOut) const;

private:
    struct Osc
    {
        float phase = 0, inc = 0, incTarget = 0, incStep = 0;
        float vibPhase = 0, vibRate = 5.2f, drift = 0, driftTarget = 0;
        float detune = 0;     // cents
        float panL = 0.707f, panR = 0.707f;
    };
    struct Voice
    {
        bool active = false, releasing = false;
        int note = -1;
        float velocity = 1, env = 0, pitch = 60, target = 60;
        uint32_t age = 0;
        std::array<std::array<Osc, kMaxUnison>, kMaxLayers> osc {};
    };

    void startVoice (Voice& v, float pitch, int note, float velocity, bool glideFromLast);
    void layoutUnison();
    float oscSample (Osc& o, float dt) const;

    double sr = 48000.0;
    CarrierSettings settings;
    std::array<Voice, kMaxVoices> voices {};
    std::array<float, kMaxLayers> layerSemis { 0, 0, 0 }, layerGain { 1, 0, 0 };
    int numLayers = 1;
    float bendSemis = 0, lastPitch = 60, voiceNorm = 1;
    float attackStep = 0.01f, releaseCoef = 0.999f, glideCoef = 0;
    uint32_t ageCounter = 0;
    int controlCountdown = 0;
    bool followMode = false;
    Rng rng { 0x1234567u };
};
} // namespace vm::dsp
