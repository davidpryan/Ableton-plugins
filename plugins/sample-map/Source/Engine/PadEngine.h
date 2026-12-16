#pragma once
// Eight-pad one-shot sampler with per-pad tune, decay, filter, pan, start, reverse and choke groups,
// plus a preview voice for auditioning library sounds.
#include "Dsp.h"
#include "Sample.h"
#include <atomic>
#include <vector>

namespace sm
{
constexpr int kNumPads = 8;

struct PadParams
{
    float levelDb = 0.0f;   // -48..+6
    float pan = 0.0f;       // -1..1
    float tune = 0.0f;      // semitones, -24..+24
    float decay = 1.0f;     // 0..1, 1 = play the whole sample
    float filter = 0.0f;    // -1..1: below 0 low-pass, above 0 high-pass, 0 = off
    float start = 0.0f;     // 0..1 of the sample (max 50 %)
    float velSens = 0.7f;   // 0..1
    int choke = 0;          // 0 = none, 1..4
    bool reverse = false;
    bool mute = false;
};

struct PadEvent
{
    int offset = 0;     // sample offset in the block
    int pad = 0;        // 0..7, or -1 for the preview voice
    float velocity = 1; // 0..1
};

class PadEngine
{
public:
    void prepare(double sampleRate);
    void reset();

    // Called from the message thread. The caller keeps the SampleData alive for at least
    // a couple of seconds after replacing it (voices fade out when their sample changes).
    void setSample(int pad, const SampleData* s) { slots[(size_t) pad].store(s); }
    const SampleData* getSample(int pad) const { return slots[(size_t) pad].load(); }
    void setPreview(const SampleData* s) { previewSlot.store(s); }

    // Audio thread. Events must be sorted by offset. Adds into out (does not clear it).
    void process(float* outL, float* outR, int numSamples, const PadEvent* events, int numEvents,
                 const PadParams* params, float previewGainDb = -6.0f);

    // Per-pad peak since the last call (for pad meters). Thread-safe.
    float takePadPeak(int pad) { return padPeak[(size_t) pad].exchange(0.0f); }
    bool anyVoiceActive() const;

private:
    struct Voice
    {
        const SampleData* s = nullptr;
        double pos = 0, inc = 1;
        float gainL = 0, gainR = 0;
        float envMul = 1, env = 1;
        float fade = 1, fadeStep = 0; // fadeStep < 0: fading out
        int filterMode = 0;           // 0 off, 1 lp, 2 hp
        Svf svfL, svfR;
        bool reverse = false, active = false;
        int end = 0;
    };
    void start(Voice& v, const SampleData* s, const PadParams& p, float vel);
    void render(Voice& v, float* l, float* r, int n, float& peak);
    void chokeGroup(int group, int exceptPad, const PadParams* params);

    double sr = 48000.0;
    std::atomic<const SampleData*> slots[kNumPads] {};
    std::atomic<const SampleData*> previewSlot { nullptr };
    Voice voices[kNumPads][2];
    Voice preview[2];
    std::atomic<float> padPeak[kNumPads] {};
};
} // namespace sm
