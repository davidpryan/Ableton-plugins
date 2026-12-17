#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>

namespace tessera
{

//==============================================================================
// Parameter indices, generated from ParamList.def
enum class PID : int
{
#define X(e, id, name, kind, mn, mx, def, centre, choices, unit, group) e,
#include "ParamList.def"
#undef X
    Count
};

constexpr int kNumParams = (int) PID::Count;
constexpr int idx (PID p) noexcept { return (int) p; }
inline PID operator+ (PID p, int offset) noexcept { return (PID) ((int) p + offset); }

// Number of parameters per repeating block (used to address A/B/C, Filter 1/2, Env 1..4, LFO 1..8)
constexpr int kOscStride    = idx (PID::oscBOn) - idx (PID::oscAOn);
constexpr int kFilterStride = idx (PID::flt2On) - idx (PID::flt1On);
constexpr int kEnvStride    = idx (PID::env2Attack) - idx (PID::env1Attack);
constexpr int kLfoStride    = idx (PID::lfo2Rate) - idx (PID::lfo1Rate);

inline PID oscParam (int osc, PID baseForOscA) noexcept    { return baseForOscA + osc * kOscStride; }
inline PID filterParam (int f, PID baseForF1) noexcept     { return baseForF1 + f * kFilterStride; }
inline PID envParam (int e, PID baseForEnv1) noexcept      { return baseForEnv1 + e * kEnvStride; }
inline PID lfoParam (int l, PID baseForLfo1) noexcept      { return baseForLfo1 + l * kLfoStride; }

constexpr int kNumOscs = 3, kNumFilters = 2, kNumEnvs = 4, kNumLfos = 8, kNumMacros = 8;

//==============================================================================
enum class ParamKind { Float, Int, Bool, Choice };

struct ParamSpec
{
    PID pid;
    const char* id;
    const char* name;
    ParamKind kind;
    float minValue, maxValue, defaultValue, skewCentre;
    const juce::StringArray* choices;
    const char* unit;
    const char* group;
};

namespace Choices
{
    extern const juce::StringArray OscEngines, WarpModes, WarpSources, FilterRoutes, SubShapes, NoiseTypes,
        FilterTypes, FilterRouting, SyncDivisions, LfoModes, Qualities, ArpModes, ArpVelModes, DistModes,
        CompModes, DelayModes;
}

// Enums matching the choice lists ------------------------------------------------
enum class OscEngine { Wavetable, Sample, Granular };
enum class WarpMode { Off, Sync, WindowSync, BendPlus, BendMinus, BendBoth, Pwm, Asym, Flip, Mirror, Squeeze, Quantize, FM, AM, RM, PhaseDist,
                      // wave 2: spectral warps (harmonic-domain, built per block from the wavetable spectrum)
                      HarmStretch, HarmShift, Smear, TiltDark, TiltBright, Comb, OddHarm, EvenHarm, PhaseScatter, SpecFold };
enum class WarpSource { OscA, OscB, OscC, Sub, Noise };
enum class FilterRoute { F1, F2, Both, Direct };
enum class SubShape { Sine, Triangle, Saw, Square, Pulse, Rounded };
enum class NoiseType { White, Pink, Brown, Blue, Crackle, Digital, Vinyl, Wind };
enum class FilterType { LP12, LP24, HP12, HP24, BP12, BP24, Notch, Peak, LadderLP, LadderHP, DiodeLP, Morph, Formant, CombPlus, CombMinus, Phaser, DirtyLP, DirtyHP };
enum class LfoMode { Retrigger, Free, Envelope };
enum class ArpMode { Up, Down, UpDown, DownUp, Converge, Random, AsPlayed, Chord };
enum class DistMode { Tube, SoftClip, HardClip, Diode, LinearFold, SineFold, Asymmetric, Rectify, Downsample, BitCrush };

/** Length of a tempo-synced division in quarter notes (beats). */
double syncDivisionInBeats (int divisionIndex) noexcept;

const std::array<ParamSpec, kNumParams>& paramSpecs();
inline const ParamSpec& spec (PID p) { return paramSpecs()[(size_t) idx (p)]; }

/** True for parameters that can be a modulation-matrix destination. */
bool isModulatable (PID p) noexcept;

/** True for parameters evaluated per voice (oscillators, filters, envs, lfos...). False for global (FX, master). */
bool isPerVoice (PID p) noexcept;

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

//==============================================================================
/** Fast audio-thread access to the current parameter values. */
class ParamCache
{
public:
    void attach (juce::AudioProcessorValueTreeState& state);

    float get (PID p) const noexcept               { return raw[(size_t) idx (p)]->load (std::memory_order_relaxed); }
    int getInt (PID p) const noexcept              { return (int) std::lround (get (p)); }
    bool getBool (PID p) const noexcept            { return get (p) >= 0.5f; }

    float getNormalised (PID p) const noexcept     { return toNormalised (p, get (p)); }
    float toNormalised (PID p, float v) const noexcept { return ranges[(size_t) idx (p)].convertTo0to1 (juce::jlimit (ranges[(size_t) idx (p)].start, ranges[(size_t) idx (p)].end, v)); }
    float fromNormalised (PID p, float n) const noexcept { return ranges[(size_t) idx (p)].convertFrom0to1 (juce::jlimit (0.0f, 1.0f, n)); }

    juce::RangedAudioParameter* parameter (PID p) const noexcept { return params[(size_t) idx (p)]; }

private:
    std::array<std::atomic<float>*, kNumParams> raw {};
    std::array<juce::RangedAudioParameter*, kNumParams> params {};
    std::array<juce::NormalisableRange<float>, kNumParams> ranges {};
};

} // namespace tessera
