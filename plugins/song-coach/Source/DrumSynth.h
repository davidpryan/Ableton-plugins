// Song Coach - tiny drum synth for the built-in preview (kick, snare, clap, hats, toms, crash, rim).
#pragma once
#include <array>
#include <cstdint>

class DrumSynth {
public:
    void prepare(double sampleRate);
    void noteOn(int gmNote, int velocity);
    void allNotesOff();
    void setVolume(float v) { vol_ = v; }
    void render(float* left, float* right, int numSamples);     // adds into the buffers
private:
    struct Voice {
        bool active = false;
        int type = 0;             // 0 kick, 1 snare, 2 clap, 3 closed hat, 4 open hat, 5 tom, 6 crash, 7 rim, 8 shaker
        double t = 0, phase = 0;
        float amp = 0, freq = 0, hp = 0, lp = 0;
        uint32_t rng = 1;
    };
    static constexpr int kVoices = 16;
    std::array<Voice, kVoices> v_ {};
    double sr_ = 44100.0;
    float vol_ = 0.8f;
    int next_ = 0;
};
