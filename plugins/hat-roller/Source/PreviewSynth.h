// Hat Roller - self-contained preview hi-hat synth (filtered noise + metallic square cluster).
#pragma once
#include <array>
#include <cstdint>

class PreviewSynth {
public:
    enum Type { Closed = 0, Open, Shaker, Click, NumTypes };

    void prepare(double sampleRate);
    void setParams(int type, float tone01, float decay01, float vol01);
    void noteOn(int note, int velocity);
    void noteOff(int note);
    void allNotesOff();
    // Adds into the given channel pointers (right may equal nullptr for mono).
    void render(float* left, float* right, int numSamples);

private:
    struct Biquad {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void setHighpass(float freq, float q, float sr);
        void setBandpass(float freq, float q, float sr);
        inline float process(float x) {
            float y = b0 * x + z1;
            z1 = b1 * x - a1 * y + z2;
            z2 = b2 * x - a2 * y;
            return y;
        }
        void reset() { z1 = z2 = 0; }
    };
    struct Voice {
        bool active = false, released = false;
        int note = 0, type = 0;
        uint32_t age = 0;
        float env = 0, envTail = 0, attack = 1, atkStep = 0;
        float decayCoef = 0.999f, tailCoef = 0.9995f, releaseCoef = 0.99f;
        float gain = 0, noiseMix = 1, metalMix = 1;
        float phase[6] {}, inc[6] {};
        uint32_t rng = 1;
        Biquad hp, bp;
        bool useBp = false;
    };
    static constexpr int kVoices = 24;
    std::array<Voice, kVoices> voices_ {};
    double sr_ = 44100.0;
    int type_ = 0;
    float tone_ = 0.5f, decay_ = 0.5f, vol_ = 0.7f;
    uint32_t counter_ = 0, seedCounter_ = 12345;
};
