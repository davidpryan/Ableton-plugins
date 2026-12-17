#pragma once

#include "params/Parameters.h"
#include <array>

namespace tessera::spectral
{

/** Spectral warps work on a 1024-sample cycle built from up to 511 harmonics. */
constexpr int kCycle = 1024;
constexpr int kHarm = kCycle / 2 - 1;
constexpr int kGuard = 3;

struct Cx { float re = 0.0f, im = 0.0f; };

/** Harmonic spectrum of one cycle, index 1..kHarm (index 0 unused). */
using Spectrum = std::array<Cx, (size_t) kHarm + 1>;

inline bool isSpectral (WarpMode m) noexcept { return (int) m >= (int) WarpMode::HarmStretch; }

/** Applies a spectral warp of strength `a` (0..1) in place. a = 0 leaves the spectrum untouched.
    The result keeps the energy of the input (within a safe gain limit) so warps do not change loudness. */
void apply (WarpMode m, float a, Spectrum& s) noexcept;

/** Inverse transform of harmonics 1..maxHarm into a cycle of kCycle samples plus kGuard wrap-around samples. */
void synthesise (const Spectrum& s, int maxHarm, float* out) noexcept;

/** Forward transform of a 2048-sample frame into the first kHarm harmonics (amplitudes normalised so that
    synthesise() reproduces the frame). Used when a wavetable is built. */
void analyse (const float* spectrumInterleaved2048, Spectrum& out) noexcept;

} // namespace tessera::spectral
