#pragma once

#include "params/Parameters.h"
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <memory>

namespace tessera
{

/** Effect types in the rack. Order of this enum is the default rack order. Never renumber (stored in presets). */
enum class FxType : int { Hyper, Distortion, Flanger, Phaser, Chorus, Delay, Compressor, Reverb, EQ, Filter, LoFi, Count };
constexpr int kNumFx = (int) FxType::Count;

juce::String fxName (FxType t);
PID fxEnableParam (FxType t);         // the "<fx> On" parameter
PID fxMixParam (FxType t);            // the "<fx> Mix" parameter (EQ has none: returns its On param)

/** Host / transport info the effects need. */
struct FxContext
{
    double sampleRate = 48000.0;
    double bpm = 120.0;
    bool isPlaying = false;
    double ppqPosition = 0.0;
};

/** Interface every effect implements. `values` holds the current (already modulated) plain value of every parameter, indexed by PID. */
class Effect
{
public:
    virtual ~Effect() = default;
    virtual void prepare (double sampleRate, int maxBlockSize) = 0;
    virtual void reset() = 0;
    virtual void process (juce::AudioBuffer<float>& buffer, int startSample, int numSamples, const float* values, const FxContext& ctx) = 0;
    /** Reported latency in samples (only the compressor lookahead / oversampling may add any). */
    virtual int getLatencySamples() const { return 0; }
    /** Tail length in seconds for hosts. */
    virtual double getTailSeconds() const { return 0.0; }
};

/**
    The global effects rack: 11 effects, user-reorderable. Runs on the summed stereo synth output.
    Bypassed effects cost nothing. Enabling an effect resets it so stale tails never pop in.
*/
class FxRack
{
public:
    FxRack();
    ~FxRack();

    void prepare (double sampleRate, int maxBlockSize);
    void reset();

    /** Process in place. values: plain parameter values indexed by PID (modulated). */
    void process (juce::AudioBuffer<float>& buffer, int numSamples, const float* values, const FxContext& ctx);

    // ---- order (message thread writes, audio thread reads) ----
    using Order = std::array<int, kNumFx>;
    void setOrder (const Order& order);
    Order getOrder() const;
    static Order defaultOrder();
    /** Move effect `type` to position `newIndex` in the chain. */
    void moveEffect (FxType type, int newIndex);

    juce::ValueTree toValueTree() const;
    void fromValueTree (const juce::ValueTree& v);
    std::atomic<int> version { 0 };

    int getLatencySamples() const;
    double getTailSeconds() const;

    /** Compressor gain reduction in dB (positive = reducing), for metering. */
    std::atomic<float> compressorGainReductionDb { 0.0f };

private:
    std::array<std::unique_ptr<Effect>, kNumFx> effects;
    std::array<std::atomic<int>, kNumFx> order;
    std::array<bool, kNumFx> wasEnabled {};
    std::array<float, kNumFx> fadeGain {};   // on/off crossfade per effect (0 = bypassed, 1 = fully in)
    float fadeStep = 1.0f / 480.0f;
    static constexpr int kMaxFadeBlock = 128;
};

} // namespace tessera
