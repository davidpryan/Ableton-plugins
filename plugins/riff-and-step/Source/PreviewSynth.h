// Riff and Step - self-contained monophonic-leaning preview synth (osc + resonant low-pass + envelopes, legato glide).
#pragma once
#include <array>
#include <cstdint>

class PreviewSynth {
public:
    enum Wave { Saw = 0, Square, Pulse, Triangle, NumWaves };
    void prepare(double sampleRate);
    // cutoff01/res01/envAmt01/decay01/glide01/vol01: 0..1
    void setParams(int wave, float cutoff01, float res01, float envAmt01, float decay01, float glide01, float vol01);
    // slide=true -> if a note is still sounding, glide the pitch instead of retriggering envelopes.
    void noteOn(int note, int velocity, bool slide);
    void noteOff(int note);
    void allNotesOff();
    void render(float* left, float* right, int numSamples);   // adds into buffers (right may be nullptr)
private:
    struct Voice {
        bool active = false, gate = false;
        int note = 60;
        float freq = 261.6f, targetFreq = 261.6f;
        float phase = 0, subPhase = 0;
        float amp = 0, ampTarget = 0, filtEnv = 0, vel = 1;
        float lp1 = 0, lp2 = 0;     // state-variable filter state
        uint32_t age = 0;
    };
    static constexpr int kVoices = 8;
    std::array<Voice, kVoices> v_ {};
    double sr_ = 44100.0;
    int wave_ = 0;
    float cutoff_ = 0.5f, res_ = 0.2f, envAmt_ = 0.4f, decay_ = 0.4f, glide_ = 0.3f, vol_ = 0.6f;
    float cutSm_ = 0.5f, resSm_ = 0.2f, volSm_ = 0.6f;   // smoothed copies used by render()
    uint32_t counter_ = 0;
    int lastNote_ = -1;
};
