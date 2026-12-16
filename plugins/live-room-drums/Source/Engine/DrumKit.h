// The whole kit: MIDI mapping, voice pools, close mics with bleed and compression,
// overheads, room mics, kit glue, stems and the groove player. Pure C++.
#pragma once
#include <array>
#include <atomic>
#include "Dsp.h"
#include "Grooves.h"
#include "Params.h"
#include "Room.h"
#include "Voice.h"

namespace lrd
{
struct Transport
{
    bool valid = false, playing = false;
    double bpm = 120, ppq = 0;
};

struct KitEvent
{
    enum Type { NoteOn, PolyPressure, Controller, AllOff };
    Type type = NoteOn;
    int a = 0;      // note or controller number
    float b = 0;    // velocity / value 0..1
};

class DrumKit
{
public:
    static constexpr int kVoicesPerDrum = 6;
    static constexpr int kMaxPending = 512;

    DrumKit();
    void prepare(double sampleRate, int maxBlock);
    void reset();
    void setParams(const float* values); // indexed like paramDefs()
    void setTransport(const Transport& t) { transport = t; }
    void setSample(int drum, const SampleData* s) { samples[(size_t) drum].store(s); }
    const SampleData* getSample(int drum) const { return samples[(size_t) drum].load(); }

    // events at a sample offset inside the next process() call
    void addEvent(int offset, const KitEvent& e);
    // outs: 2 + 2 * kNumStems channel pointers (main L/R, then one stereo pair per stem; null pairs allowed).
    // routedMask: bit k set = stem k goes to its own pair instead of the main mix.
    void process(float* const* outs, int n, unsigned routedMask);

    // UI feedback (written by the audio thread)
    std::array<std::atomic<float>, kNumDrums> hit {};   // last hit velocity, decays in the UI
    std::array<std::atomic<float>, kNumStems> stemPeak {};
    std::atomic<float> mainPeakL { 0 }, mainPeakR { 0 }, roomGr { 0 }, glueGr { 0 };
    std::atomic<int> grooveStep { -1 };
    int activeVoices() const;

private:
    struct Pending { int64_t time; KitEvent e; };
    void handle(const KitEvent& e);
    void trigger(int art, float vel);
    void renderChunk(float* const* outs, int offset, int n, unsigned routedMask);
    void scheduleGroove(int n);
    float curveVelocity(float v) const;

    double sr = 44100;
    int maxBlock = 512;
    std::vector<float> values;
    Transport transport;
    int64_t now = 0;
    double freePpq = 0;

    std::array<std::array<DrumVoice, kVoicesPerDrum>, kNumDrums> voices;
    std::array<int, kNumDrums> poolSize {};
    std::array<std::atomic<const SampleData*>, kNumDrums> samples {};
    std::array<DrumShape, kNumDrums> shapes {};
    Rng rng;
    uint32_t hitCounter = 1;
    float hatOpen = 0;
    bool hatCcSeen = false;

    std::array<Pending, kMaxPending> pending {};
    int numPending = 0;

    // per-drum mix state
    struct Channel
    {
        float closeGain = 1, closeTarget = 1;
        float panL = 0.7f, panR = 0.7f, panLT = 0.7f, panRT = 0.7f;
        float ohSend = 0.5f, ohTarget = 0.5f, roomSend = 0.5f, roomTarget = 0.5f;
        float bleed = 0, bleedTarget = 0;
        float mute = 1, muteTarget = 1;
        float ohGainL = 0.7f, ohGainR = 0.7f; float ohDelL = 1, ohDelR = 1;
        float roomL = 0.7f, roomR = 0.7f;
        Compressor comp;
        DelayLine ohLine;
    };
    std::array<Channel, kNumDrums> ch;
    std::vector<float> src[kNumDrums];

    DelayLine bleedLine;
    OnePoleLP bleedLP, bleedHP;
    Svf ohHpL, ohHpR;
    Room room;
    Compressor glue;
    float closeMaster = 1, closeMasterT = 1, ohMaster = 1, ohMasterT = 1, roomMaster = 1, roomMasterT = 1;
    float out = 1, outT = 1, bleedMaster = 1;
    float smooth = 0.001f;
    std::array<float, kNumStems> peaks {};
    float peakL = 0, peakR = 0;
};
} // namespace lrd
