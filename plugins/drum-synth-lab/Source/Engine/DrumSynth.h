// Eight synth slots, MIDI handling, chokes, chromatic play with glide, and the mix bus. Pure C++.
#pragma once
#include <array>
#include <atomic>
#include <vector>
#include "Voice.h"

namespace dsl
{
struct SynthEvent
{
    enum Type { NoteOn, NoteOff, PitchBend, AllOff, SlotHit };
    Type type;
    int a;     // note, or slot for SlotHit
    float b;   // velocity 0..1, or bend -1..1
};

class DrumSynth
{
public:
    static constexpr int kVoicesPerSlot = 6;

    void prepare(double sampleRate, int maxBlock);
    void setParams(const float* values); // full value vector indexed like paramDefs()
    void addEvent(int offset, const SynthEvent& e);
    // Renders stereo into L/R (overwrites). Events added since the last call are applied at their offsets.
    void process(float* left, float* right, int n);
    void reset();

    // UI feedback
    float slotActivity(int s) const { return activity[(size_t) s].load(std::memory_order_relaxed); }
    float outputPeak() const { return outPeak.load(std::memory_order_relaxed); }
    int activeVoices() const;

    // Renders one slot's hit, mono, for the editor's waveform view and the tests.
    static void renderPreview(const float* values, int slot, float sampleRate, float* out, int n, float velocity = 1.0f);

private:
    void handle(const SynthEvent& e);
    void triggerSlot(int slot, float velocity, float ratio, int note, bool chromatic);
    void renderSegment(int start, int n);

    double sr = 48000.0;
    std::vector<float> vals;
    std::array<std::array<Voice, kVoicesPerSlot>, kNumSlots> voices;
    std::array<std::array<int, kVoicesPerSlot>, kNumSlots> voiceNote {};
    std::array<std::array<float, kVoicesPerSlot>, kNumSlots> voiceVel {};
    std::array<std::atomic<float>, kNumSlots> activity {};
    std::atomic<float> outPeak { 0 };

    struct Pending { int offset; SynthEvent e; };
    std::vector<Pending> pending;

    std::vector<float> mono, busL, busR;

    // chromatic / glide state
    float lastRatio = 1.0f;
    std::array<bool, 128> held {};
    int heldCount = 0;
    float bend = 1.0f;

    // smoothed mix gains
    std::array<float, kNumSlots> gainL {}, gainR {};
    float outGain = 1.0f;

    // bus compressor
    float compEnv = 0.0f;
};
} // namespace dsl
