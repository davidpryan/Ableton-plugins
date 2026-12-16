// Hum to MIDI - beatbox triggers: onset detector, spectral features and a trainable
// nearest-prototype classifier (kick / snare / hat / one user sound).
#pragma once
#include "Common.h"

namespace hm {

constexpr int kNumFeatures = 9;
constexpr int kNumClasses = 4;
constexpr int kMaxExamples = 16;
using Features = std::array<float, kNumFeatures>;

inline const char* className(int c)
{
    static const char* n[] = { "Kick", "Snare", "Hat", "Perc" };
    return (c >= 0 && c < kNumClasses) ? n[c] : "?";
}

struct ClassModel {
    std::vector<Features> examples;     // user training (newest last)
    Features prototype {};              // mean of examples, or the built-in default
    bool hasDefault = false;            // built-in prototype available (Perc has none)
    bool enabled() const { return hasDefault || !examples.empty(); }
};

class Beatbox {
public:
    struct Hit {
        int offset = 0;
        int cls = 0;
        int velocity = 100;
        Features features {};
        float distance = 0.f;
    };

    void prepare(double sampleRate);
    void reset();
    void setSensitivity(float s01) { sens_ = std::clamp(s01, 0.f, 1.f); }
    void setGateDb(float db) { gateDb_ = db; }
    void setVelSens(float v) { velSens_ = std::clamp(v, 0.f, 1.f); }

    // Feeds native samples; appends a Hit whenever a sound has been captured and classified.
    void process(const float* x, int n, std::vector<Hit>& hits);

    // Training: add an example to a class (and recompute its prototype), clear one class.
    void addExample(int cls, const Features& f);
    void clearClass(int cls);
    int exampleCount(int cls) const { return (int) models_[(size_t) cls].examples.size(); }
    const ClassModel& model(int cls) const { return models_[(size_t) cls]; }
    void setExamples(int cls, const std::vector<Features>& ex);

    int classify(const Features& f, float* distance = nullptr) const;
    Features extract(const float* x, int n) const;     // public for tests

    int windowSize() const { return fftN_; }

    // Synthetic reference sounds the default prototypes are built from (also used by tests).
    static void makeReference(int cls, double sr, std::vector<float>& out, uint32_t seed = 1);

private:
    void rebuildDefaults();
    void recompute(int cls);

    double sr_ = 44100.0;
    int fftN_ = 512;
    std::array<ClassModel, kNumClasses> models_;
    float sens_ = 0.6f, gateDb_ = -45.f, velSens_ = 0.7f;
    // onset detection
    float hpX1_ = 0.f, hpY1_ = 0.f, hpA_ = 0.995f;
    float fast_ = 0.f, slow_ = 0.f, fastA_ = 0.f, fastR_ = 0.f, slowA_ = 0.f, slowR_ = 0.f;
    int refractory_ = 0, refractoryLen_ = 3000;
    bool capturing_ = false;
    int capPos_ = 0;
    float capPeak_ = 0.f;
    std::vector<float> cap_;
    std::vector<float> pre_;            // short pre-roll so the attack is inside the window
    int preLen_ = 64, prePos_ = 0;
    mutable std::vector<float> re_, im_;
};

} // namespace hm
