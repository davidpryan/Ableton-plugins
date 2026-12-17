#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <vector>
#include <atomic>
#include <memory>
#include "SwapSlot.h"
#include "SpectralWarp.h"

namespace tessera
{

/**
    A band-limited, mip-mapped wavetable.

    Each frame is a single cycle of kFrameSize samples. For every frame we keep
    kNumMips copies; copy k contains only harmonics 1..(kFrameSize/2 >> k), so
    playback can pick the copy whose highest harmonic stays below Nyquist.
    Each stored cycle has kGuard extra samples so interpolation never wraps.
*/
class WavetableData
{
public:
    static constexpr int kFrameSize = 2048;
    static constexpr int kGuard = 3;
    static constexpr int kStride = kFrameSize + kGuard;
    static constexpr int kNumMips = 11;      // 1024, 512 ... 1 harmonics
    static constexpr int kMaxFrames = 256;

    /** Build from raw single-cycle frames (each kFrameSize samples, any number up to kMaxFrames). */
    WavetableData (const juce::String& name, const std::vector<std::vector<float>>& frames, bool normalise = true);

    int getNumFrames() const noexcept             { return numFrames; }
    const juce::String& getName() const noexcept  { return name; }

    /** Pointer to the start of frame f's mip m (kStride samples, last kGuard are wraparound copies). */
    const float* getFrame (int frame, int mip) const noexcept
    {
        return data.data() + ((size_t) mip * (size_t) numFrames + (size_t) frame) * (size_t) kStride;
    }

    /** Harmonic spectrum (harmonics 1..511) of a frame, used by the spectral warps. */
    const spectral::Spectrum& getSpectrum (int frame) const noexcept { return spectra[(size_t) frame]; }

    /** The full-bandwidth frames, as supplied (after normalising). For drawing and export. */
    const std::vector<std::vector<float>>& getSourceFrames() const noexcept { return sourceFrames; }

    /** Pick a mip level for a playback increment (cycles per sample). */
    static int mipForIncrement (float cyclesPerSample) noexcept
    {
        // highest harmonic of mip k is 1024 >> k; need (1024 >> k) * inc < 0.5 (with a little headroom)
        const float maxHarm = 0.45f / juce::jmax (1.0e-7f, cyclesPerSample);
        int k = 0;
        float h = 1024.0f;
        while (k < kNumMips - 1 && h > maxHarm) { h *= 0.5f; ++k; }
        return k;
    }

    /** Serialise to/from a compact base64 blob (stores source frames as 16-bit). */
    juce::String toBase64() const;
    static std::unique_ptr<WavetableData> fromBase64 (const juce::String& name, const juce::String& blob);

    /** Import a .wav: frames are split every `cycleLength` samples (0 = guess: 2048 if it divides, else whole file as one cycle resampled). */
    static std::unique_ptr<WavetableData> fromAudioFile (const juce::File& file, int cycleLength = 0);
    static std::unique_ptr<WavetableData> fromAudioBuffer (const juce::String& name, const juce::AudioBuffer<float>& buffer, double sampleRate, int cycleLength = 0);

    /** Write the frames as a .wav of N * 2048 samples (Serum/Vital compatible layout). */
    bool exportToWav (const juce::File& file) const;

    // optional: id of the factory table this came from (empty for user tables)
    juce::String factoryId;

private:
    juce::String name;
    int numFrames = 0;
    std::vector<float> data;
    std::vector<std::vector<float>> sourceFrames;
    std::vector<spectral::Spectrum> spectra;
};

//==============================================================================
/** Procedurally generated factory wavetables. */
namespace FactoryTables
{
    juce::StringArray getNames();
    juce::StringArray getCategories();           // parallel to getNames()
    std::unique_ptr<WavetableData> create (int index);
    std::unique_ptr<WavetableData> createByName (const juce::String& name);
    int indexOf (const juce::String& name);

    /** Evaluate a formula like "sin(2*pi*x) * (1-y) + saw(x)*y" for every frame. Returns nullptr and sets error on failure. */
    std::unique_ptr<WavetableData> fromFormula (const juce::String& formula, int numFrames, juce::String& error);
}

using WavetableSlot = SwapSlot<WavetableData>;

} // namespace tessera
