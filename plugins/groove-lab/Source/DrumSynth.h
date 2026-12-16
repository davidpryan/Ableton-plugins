// Groove Lab - self-contained 8-voice preview drum synth (one monophonic voice per lane).
#pragma once
#include <array>
#include <cstdint>

class DrumSynth {
public:
    static constexpr int kVoices = 8;   // 0 kick 1 snare 2 clap 3 closed hat 4 open hat 5 rim 6 perc 7 shaker
    void prepare(double sampleRate);
    void setKit(int kit) { kit_ = kit < 0 ? 0 : (kit > 2 ? 2 : kit); }   // 0 Garage, 1 Dub, 2 Dirty
    void setLane(int voice, float level, float decay01);               // level 0..1.5, decay 0..1 (0.5 = normal)
    void trigger(int voice, int velocity);
    void allOff();
    void render(float* left, float* right, int numSamples);
    static int voiceForNote(int midiNote);   // General MIDI style mapping
private:
    struct Voice {
        bool active = false;
        int vel = 0;
        double t = 0;            // seconds since trigger
        double ph[8] {};
        float lp1 = 0, lp2 = 0, bp1 = 0, bp2 = 0;
        uint32_t rng = 1;
    };
    float renderVoice(int index, Voice& v);
    std::array<Voice, kVoices> voices_ {};
    std::array<float, kVoices> level_ {}, decay_ {};
    double sr_ = 44100.0;
    int kit_ = 0;
    uint32_t seedCounter_ = 1;
};
