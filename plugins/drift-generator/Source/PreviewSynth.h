// Drift Generator - small polyphonic pad/bell synth with a built-in reverb, so the loops can be heard without
// loading an instrument. All memory is allocated in prepare(); render() never allocates.
#pragma once
#include <array>
#include <vector>
#include <cstdint>

class PreviewSynth {
public:
    void prepare(double sampleRate);
    // wave: 0 Sine, 1 Triangle, 2 Soft saw, 3 Pad. attack/release/cutoff/space are 0..1 panel values.
    void setParams(int wave, float attack01, float release01, float cutoff01, float space01, float volume);
    void noteOn(int note, int velocity);
    void noteOff(int note);
    void allNotesOff();
    void render(float* left, float* right, int numSamples);

private:
    struct Voice {
        bool active = false, gate = false, attacking = false;
        int note = 0;
        float vel = 0.f, freq = 440.f, env = 0.f, lp1 = 0.f, lp2 = 0.f, pan = 0.5f;
        double ph1 = 0.0, ph2 = 0.0, ph3 = 0.0;
        uint32_t age = 0;
    };
    struct Comb { std::vector<float> buf; int idx = 0; float store = 0.f; };
    struct Allpass { std::vector<float> buf; int idx = 0; };

    void renderVoices(float* l, float* r, int n);
    void renderReverb(float* l, float* r, int n);

    static constexpr int kVoices = 16;
    std::array<Voice, kVoices> voices;
    double sr = 44100.0;
    int wave = 3;
    float atkCoef = 0.001f, relCoef = 0.9999f, cutCoef = 0.2f, space = 0.3f, volume = 0.6f;
    uint32_t ageCounter = 0;
    std::array<Comb, 8> combs;        // 4 per channel
    std::array<Allpass, 4> allpasses; // 2 per channel
    float damp = 0.35f, feedback = 0.86f;
    std::vector<float> scratchL, scratchR;
};
