// Hum to MIDI - small built-in synth so you can hear the MIDI you are making:
// a polyphonic lead (saw / square / triangle / sine with a low-pass) and four one-shot drums.
#pragma once
#include <array>
#include <cstdint>

class PreviewSynth {
public:
    enum Wave { Saw = 0, Square, Triangle, Sine, NumWaves };
    void prepare(double sampleRate);
    void setParams(int wave, float tone01, float glide01, int bendRange);
    void noteOn(int note, int velocity, int drumClass);
    void noteOff(int note);
    void pitchBend(int value14);
    void allNotesOff();
    // Adds `gain` * synth into the buffers.
    void render(float* left, float* right, int numSamples, float gain);

private:
    struct Voice {
        bool active = false, gate = false;
        int note = 60;
        float freq = 261.6f, target = 261.6f, phase = 0.f;
        float amp = 0.f, vel = 1.f;
        float lp1 = 0.f, lp2 = 0.f;
        uint32_t age = 0;
    };
    struct Drum {
        bool active = false;
        int cls = 0;
        float t = 0.f, vel = 1.f, phase = 0.f, hp1 = 0.f, lp = 0.f;
    };
    static constexpr int kVoices = 8, kDrums = 6;
    std::array<Voice, kVoices> v_ {};
    std::array<Drum, kDrums> d_ {};
    double sr_ = 44100.0;
    int wave_ = Saw, bendRange_ = 2;
    float tone_ = 0.5f, glide_ = 0.1f, bend_ = 0.f, bendSm_ = 0.f;
    uint32_t counter_ = 0, noise_ = 12345u;
};
