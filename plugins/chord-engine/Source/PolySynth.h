// Chord Engine - small polyphonic preview synth so the plug-in makes sound on its own.
#pragma once
#include <array>
#include <cstdint>

class PolySynth {
public:
    enum Wave { Pad = 0, Keys, Pluck, Organ, Glass, NumWaves };
    void prepare(double sampleRate);
    void setParams(int wave, float cutoff01, float attack01, float release01, float volume01);
    void noteOn(int note, int velocity);
    void noteOff(int note);
    void allNotesOff();
    void render(float* left, float* right, int numSamples);   // adds into the buffers
private:
    struct Voice {
        bool active = false, released = false;
        int note = 0, wave = 0;
        uint32_t age = 0;
        double p1 = 0, p2 = 0, p3 = 0, inc = 0;
        float env = 0, amp = 0, fenv = 1, z1 = 0, z2 = 0, z3 = 0, z4 = 0, pan = 0.5f, gain = 0, fm = 0;
    };
    static constexpr int kVoices = 24;
    std::array<Voice, kVoices> v_ {};
    double sr_ = 44100.0;
    int wave_ = 0; float cutoff_ = 0.6f, attack_ = 0.1f, release_ = 0.3f, vol_ = 0.6f;
    uint32_t counter_ = 0;
};
