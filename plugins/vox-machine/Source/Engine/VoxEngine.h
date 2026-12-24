#pragma once
// Vox Machine engine: voice in, carrier (internal synth from MIDI, a synth that follows the
// voice, or the sidechain), and one of three voicing engines (Vocoder, Talkbox, Choir), then
// ensemble, width, sibilance pass-through, dry voice and output safety.

#include "CarrierSynth.h"
#include "Ensemble.h"
#include "Params.h"
#include "PitchTracker.h"
#include "Talkbox.h"
#include "Vocoder.h"
#include <array>
#include <atomic>
#include <vector>

namespace vm
{
class VoxEngine
{
public:
    static constexpr int kDisplayBands = 40;

    void prepare (double sampleRate, int maxBlockSize);
    void reset();
    void setParams (const ParamValues& p);

    void noteOn (int note, float velocity01);
    void noteOff (int note);
    void allNotesOff();
    void setPitchBend (float semitones) { synth.setPitchBend (semitones); }

    // inL/inR: the voice (main input). scL/scR: sidechain carrier, may be null.
    // Any block length works; it is processed in internal chunks.
    void process (const float* inL, const float* inR, const float* scL, const float* scR,
                  float* outL, float* outR, int numSamples);

    // ---- telemetry for the editor (any thread)
    int displayBandCount() const { return displayCount.load (std::memory_order_relaxed); }
    float displayBand (int i) const { return display[(size_t) i].load (std::memory_order_relaxed); }
    float displayBandHz (int i) const { return displayHz[(size_t) i].load (std::memory_order_relaxed); }
    float voiceLevel() const { return voiceMeter.load (std::memory_order_relaxed); }
    float outputLevel() const { return outMeter.load (std::memory_order_relaxed); }
    float carrierLevel() const { return carrierMeter.load (std::memory_order_relaxed); }
    float trackedMidi() const { return tracked.load (std::memory_order_relaxed); } // 0 when unvoiced
    int heldNotes (int* out, int maxOut) const;

    double getSampleRate() const { return sr; }

private:
    void processChunk (const float* inL, const float* inR, const float* scL, const float* scR, float* outL, float* outR, int n);
    void runFollow (const float* mono, int n);
    void updateDisplay();

    static constexpr int kChunk = 256;
    double sr = 48000.0;
    ParamValues params = defaultParamValues();

    dsp::CarrierSynth synth;
    dsp::Whitener whitener;
    dsp::Vocoder vocoder;
    dsp::Talkbox talkbox;
    dsp::VowelBank vowels;
    dsp::Ensemble ensemble;
    dsp::PitchTracker tracker;
    std::array<dsp::Biquad, 2> sibHp {};
    std::array<dsp::DcBlocker, 2> dc {};

    std::vector<float> mono, carL, carR, level, wetL, wetR, auxL, auxR, sib;
    std::vector<float> trackRing, trackFrame;
    int trackPos = 0, trackHop = 256, trackCountdown = 0, unvoicedRun = 0;
    bool followGate = false;
    int followNote = -1000;

    float voiceRms = 0, voiceRmsSlow = 0, presence = 0, levelSmooth = 0, scPresence = 0;
    float rmsCoef = 0, slowCoef = 0, presCoef = 0, levelCoef = 0;
    float outGain = 1, outGainTarget = 1;
    int lastMode = -1, lastCarrier = -1;

    std::array<std::atomic<float>, kDisplayBands> display {}, displayHz {};
    std::atomic<int> displayCount { 20 };
    std::atomic<float> voiceMeter { 0 }, outMeter { 0 }, carrierMeter { 0 }, tracked { 0 };
    std::atomic<int> heldCount { 0 };
    std::array<std::atomic<int>, 8> held {};
    float outPeak = 0;
};
} // namespace vm
