#pragma once
// JUCE-free procedural ambience engine: rain, street, room tone and crowd beds
// with a shared master section (movement, muffle, space, tone, filters, width).
#include <atomic>
#include <memory>
#include "Params.h"
#include "Layers.h"

namespace fr
{
class FieldEngine
{
public:
    FieldEngine();
    void prepare (double sampleRate);
    void reset (uint32_t seed);                       // re-seeds every random event and clears all state
    void setParams (const float* values);             // kNumParams values in their natural units
    void process (float* left, float* right, int numSamples);   // overwrites the buffers

    // smoothed output level per layer (rain, street, room, crowd), for the UI
    std::atomic<float> layerLevel[4];
    std::atomic<float> masterLevel { 0.f };

private:
    struct Reverb
    {
        struct Comb { std::vector<float> buf; int pos = 0; float lp = 0.f; };
        struct Allpass { std::vector<float> buf; int pos = 0; };
        Comb comb[2][4]; Allpass ap[2][2];
        void prepare (float sr);
        void process (float inL, float inR, float& outL, float& outR);
        float feedback = 0.82f, damp = 0.35f;
    };

    float sr = 44100.f;
    float p[kNumParams] = {};
    float gLayer[4] = { 0, 0, 0, 0 };
    float gOut = 1.f, gSpace = 0.f, gMovement = 0.f, gMuffle = 0.f, gTone = 0.f, gWidth = 1.f;
    float smoothA = 0.001f;
    int lastSeed = -1;
    bool snapLayers = true;
    float lastLow = -1.f, lastHigh = -1.f, lastMuffle = -1.f;

    RainLayer rain; StreetLayer street; RoomLayer room; CrowdLayer crowd;
    Reverb reverb;
    Rng rng;
    SlowNoise movementNoise;
    OnePole muffleLp[2][2], toneLp[2];
    Biquad hp[2], lp[2];
    float levelSmooth[4] = { 0, 0, 0, 0 };
};
} // namespace fr
