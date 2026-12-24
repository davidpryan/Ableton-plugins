// One drum channel: plays its sample with pitch, length, velocity, tone, pan and click-free retriggering.
// Pure C++, no allocation.
#pragma once
#include "BuiltIns.h"

namespace ks
{
struct ChannelSettings
{
    float levelDb = 0.0f;
    float pan = 0.0f;      // -1..1
    float pitch = 0.0f;    // semitones
    float length = 1.0f;   // 0..1; 1 = the whole sample
    float velocity = 0.7f; // -1..1: how much hit strength changes loudness (negative = softer hits are louder)
    float tone = 0.0f;     // -1..1: darker .. thinner
    float start = 0.0f;    // 0..0.9 of the sample skipped
    bool gate = false;     // stop when the note or step ends
};

float velocityGain(float velocity01, float response);
double lengthSeconds(float length); // 10 ms .. 6 s

class Channel
{
public:
    void prepare(double sampleRate);
    // `sample` must stay alive until the next reset() or trigger(); the processor keeps retired samples.
    // gateSamples < 0 holds until release() is called.
    void trigger(const Sample* sample, const ChannelSettings&, float velocity01, int gateSamples);
    void release();  // note-off for gated channels
    void choke();    // silence quickly
    void reset();
    // Adds `n` samples into left/right.
    void render(float* left, float* right, int n, const ChannelSettings&);
    bool active() const { return voices[0].sample != nullptr || voices[1].sample != nullptr; }

private:
    struct Voice
    {
        const Sample* sample = nullptr;
        double pos = 0.0;
        float env = 1.0f, fade = 1.0f, fadeStep = 0.0f, vel = 1.0f, lpL = 0.0f, lpR = 0.0f;
        int gate = -1;
        bool gated = false;
    };
    void fadeOut(Voice&, float ms);
    void renderVoice(Voice&, float* left, float* right, int n, const ChannelSettings&, float toL, float toR);

    double sr = 48000.0;
    Voice voices[2];
    int current = 0;
    float gainL = 0.0f, gainR = 0.0f;
    bool fresh = true;
};
} // namespace ks
