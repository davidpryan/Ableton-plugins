#pragma once

#include "Wavetable.h"
#include "SpectralWarp.h"
#include "params/Parameters.h"
#include <array>

namespace tessera
{

/** A loaded sample for the Sample and Granular engines. */
struct SampleData
{
    juce::String name;
    juce::String filePath;          // empty for the built-in sample
    juce::AudioBuffer<float> buffer; // 1 or 2 channels
    double sampleRate = 48000.0;
    int rootNote = 60;

    static std::unique_ptr<SampleData> fromFile (const juce::File& f);
    static std::unique_ptr<SampleData> createBuiltIn();   // procedurally generated texture
};

using SampleSlot = SwapSlot<SampleData>;

/** Per-block settings for one oscillator in one voice. "0" values are at the block start, "1" at the end. */
struct OscRenderParams
{
    OscEngine engine = OscEngine::Wavetable;
    float freq0 = 440.0f, freq1 = 440.0f;
    float level0 = 0, level1 = 0;
    float pan = 0;
    float pos0 = 0, pos1 = 0;
    WarpMode warp = WarpMode::Off, warp2 = WarpMode::Off;
    float warpAmt0 = 0, warpAmt1 = 0, warp2Amt0 = 0, warp2Amt1 = 0;
    int voices = 1;
    float detune = 0.2f, blend = 0.75f, width = 1.0f;
    float grainSize = 0.08f, grainDensity = 0.5f, grainSpray = 0.1f;
    bool keyTrack = true;
    bool highQuality = false;
};

/** One oscillator of one voice: wavetable with up to 16 unison voices, or sample / granular playback. */
class Oscillator
{
public:
    static constexpr int kMaxUnison = 16;
    static constexpr int kMaxGrains = 32;

    void prepare (double sampleRate) noexcept { sr = sampleRate; invSr = 1.0 / sampleRate; }
    void noteOn (float startPhase, float randomPhase, juce::uint32 seed) noexcept;
    void reset() noexcept;

    /**
        Adds the oscillator into outL/outR and writes its mono signal into outMono (used as an FM/AM source).
        fmSource may be null. table/sample may be null (the oscillator then outputs silence).
    */
    void render (const OscRenderParams& p, const WavetableData* table, const SampleData* sample,
                 const float* fmSource, float* outL, float* outR, float* outMono, int numSamples) noexcept;

private:
    void renderWavetable (const OscRenderParams& p, const WavetableData& table, const float* fm, float* outL, float* outR, float* outMono, int n) noexcept;
    void renderSample (const OscRenderParams& p, const SampleData& s, float* outL, float* outR, float* outMono, int n) noexcept;
    void renderGranular (const OscRenderParams& p, const SampleData& s, float* outL, float* outR, float* outMono, int n) noexcept;

    /** Rebuilds the spectrally warped cycle when its inputs changed (at most every kSpecInterval samples). */
    void updateSpectralCycle (const OscRenderParams& p, const WavetableData& table, float maxIncrement, float phaseWarpFactor) noexcept;

    float nextRandom() noexcept { rng = rng * 1664525u + 1013904223u; return (float) (rng >> 8) / 16777216.0f; }

    double sr = 48000.0, invSr = 1.0 / 48000.0;
    std::array<double, kMaxUnison> phase {};
    std::array<double, kMaxUnison> samplePos {};
    juce::uint32 rng = 1;
    float randomPhaseAmount = 1.0f, startPhaseValue = 0.0f;

    // spectral warp state: a cycle rebuilt from the wavetable spectrum, crossfaded from the previous one
    static constexpr int kSpecInterval = 256;
    struct SpectralCycle
    {
        std::array<float, (size_t) spectral::kCycle + spectral::kGuard> prev {}, cur {};
        int age = kSpecInterval;
        bool valid = false;
        int frameA = -1, frameB = -1, maxHarm = -1;
        float frac = -1.0f, amt1 = -1.0f, amt2 = -1.0f;
        WarpMode mode1 = WarpMode::Off, mode2 = WarpMode::Off;
        const WavetableData* table = nullptr;
    } specCycle;
    spectral::Spectrum specScratch {}, specScratchB {};

    struct Grain { bool active = false; double pos = 0, inc = 1; int length = 0, age = 0; float gainL = 0, gainR = 0; };
    std::array<Grain, kMaxGrains> grains {};
    double grainTimer = 0.0;
};

//==============================================================================
/** Sub oscillator (band-limited with polyBLEP). */
class SubOscillator
{
public:
    void prepare (double sampleRate) noexcept { sr = sampleRate; }
    void noteOn() noexcept { phase = 0.0; triState = -1.0f; }   // start at the trough so the integrated triangle is centred
    void render (SubShape shape, float freq0, float freq1, float level0, float level1, float pan,
                 float* outL, float* outR, float* outMono, int n) noexcept;
private:
    double sr = 48000.0, phase = 0.0;
    float triState = 0.0f;
};

/** Noise generator with several colours / textures. */
class NoiseGenerator
{
public:
    void prepare (double sampleRate) noexcept { sr = sampleRate; }
    void noteOn (juce::uint32 seed) noexcept { rng = seed | 1u; }
    void render (NoiseType type, float color, float noteFreq, bool keyTrack, float level0, float level1, float pan,
                 float* outL, float* outR, float* outMono, int n) noexcept;
private:
    float white() noexcept { rng = rng * 1664525u + 1013904223u; return (float) (int) rng * (1.0f / 2147483648.0f); }
    double sr = 48000.0;
    juce::uint32 rng = 1;
    float pink[2][7] {};
    float brown[2] {}, prevWhite[2] {}, held[2] {}, holdPhase = 0, crackleEnv = 0, windPhase = 0, windBp[2][2] {}, lp[2] {};
};

} // namespace tessera
