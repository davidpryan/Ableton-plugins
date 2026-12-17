// Vocal Coach (from Hum to MIDI) - real-time monophonic pitch tracker (YIN on a decimated signal).
#pragma once
#include "Common.h"

namespace vc {

class PitchTracker {
public:
    enum Range { Low = 0, Mid, High, NumRanges };   // low voice / mid voice / high voice and whistle

    struct Frame {
        int offset = 0;         // native sample offset in the block where the frame completed
        bool voiced = false;    // a confident pitch above the gate
        float midi = 0.f;       // detected pitch (fractional MIDI note), median-smoothed
        float rawMidi = 0.f;    // unsmoothed estimate
        float confidence = 0.f; // 0..1 (1 - YIN aperiodicity)
        float rmsDb = -120.f;   // level of the analysis window
    };

    void prepare(double sampleRate);
    void reset();
    void setRange(int r);
    void setGateDb(float db) { gateDb_ = db; }
    void setThreshold(float t) { yinThresh_ = t; }

    // Feeds n native-rate samples; appends one Frame per analysis hop that completes in this block.
    void process(const float* x, int n, std::vector<Frame>& out);

    double decimatedRate() const { return srD_; }
    int hopNative() const { return hop_ * dec_; }
    double frameSeconds() const { return hop_ / srD_; }
    // Frequency range of the current setting
    float minHz() const { return minHz_; }
    float maxHz() const { return maxHz_; }

private:
    struct Biquad {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
        void lowpass(double sr, double fc, double q);
        float tick(float x) { const float y = b0 * x + z1; z1 = b1 * x - a1 * y + z2; z2 = b2 * x - a2 * y; return y; }
    };

    void configure();
    void analyse(Frame& f);

    double sr_ = 44100.0, srD_ = 22050.0;
    int dec_ = 2, decPhase_ = 0;
    Biquad aa1_, aa2_;
    int range_ = Mid;
    float minHz_ = 75.f, maxHz_ = 1500.f;
    int window_ = 512, tauMin_ = 10, tauMax_ = 300, hop_ = 128;
    std::vector<float> ring_;       // decimated history, size bufLen_
    int bufLen_ = 1024, writePos_ = 0, sinceHop_ = 0, filled_ = 0;
    std::vector<float> frame_, diff_;
    float gateDb_ = -48.f, yinThresh_ = 0.18f;
    std::array<float, 5> hist_ {};
    int histCount_ = 0;
};

} // namespace vc
