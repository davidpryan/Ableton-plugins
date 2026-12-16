// Seed Synth: the genome. Every sound is a vector of normalized genes (0..1).
// The synth engine, the garden (mutation) and the sound matcher all work on this vector.
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>

namespace seed
{
enum class Group : int { Tone = 0, Pitch, Filter, Envelope, Motion, Space, Count };
constexpr int kNumGroups = (int) Group::Count;

inline const char* groupName(Group g)
{
    static const char* names[] = { "Tone", "Pitch", "Filter", "Envelope", "Motion", "Space" };
    return names[(int) g];
}

enum Gene : int
{
    // Tone
    Osc1Wave, Osc2Wave, Osc2Level, FmAmount, SubLevel, NoiseLevel, NoiseColour, Fold,
    // Pitch
    Osc1Pitch, Osc2Pitch, Detune, PitchEnv, PitchDecay, Vibrato,
    // Filter
    FilterType, Cutoff, Resonance, Drive, KeyTrack, FilterEnv,
    // Envelope
    AmpAttack, AmpDecay, AmpSustain, AmpRelease, ModAttack, ModDecay, FmEnv,
    // Motion
    LfoRate, LfoShape, LfoFilter, LfoAmp, LfoFm, Spread,
    // Space
    Chorus, DelayMix, DelayTime, DelayFeedback, ReverbMix, ReverbSize,
    NumGenes
};

struct GeneInfo
{
    const char* id;    // parameter id suffix, stable forever (used in saved sets)
    const char* name;  // display name
    Group group;
    float def;         // default normalized value
    float weight;      // how strongly random mutation moves this gene (0..1)
    bool bipolar;      // 0.5 means "off"
};

inline const GeneInfo& geneInfo(int g)
{
    static const GeneInfo table[NumGenes] = {
        { "osc1_wave",   "Osc 1 Shape",   Group::Tone,     0.66f, 1.0f, false },
        { "osc2_wave",   "Osc 2 Shape",   Group::Tone,     0.66f, 1.0f, false },
        { "osc2_level",  "Osc 2 Level",   Group::Tone,     0.50f, 0.8f, false },
        { "fm_amount",   "FM Amount",     Group::Tone,     0.00f, 0.8f, false },
        { "sub_level",   "Sub",           Group::Tone,     0.00f, 0.6f, false },
        { "noise_level", "Noise",         Group::Tone,     0.00f, 0.6f, false },
        { "noise_col",   "Noise Colour",  Group::Tone,     0.50f, 0.8f, false },
        { "fold",        "Wavefold",      Group::Tone,     0.00f, 0.6f, false },

        { "osc1_pitch",  "Osc 1 Pitch",   Group::Pitch,    0.50f, 0.5f, true },
        { "osc2_pitch",  "Osc 2 Pitch",   Group::Pitch,    0.50f, 0.7f, true },
        { "detune",      "Detune",        Group::Pitch,    0.15f, 0.8f, false },
        { "pitch_env",   "Pitch Env",     Group::Pitch,    0.50f, 0.6f, true },
        { "pitch_decay", "Pitch Decay",   Group::Pitch,    0.30f, 0.8f, false },
        { "vibrato",     "Vibrato",       Group::Pitch,    0.00f, 0.4f, false },

        { "filter_type", "Filter Type",   Group::Filter,   0.00f, 0.5f, false },
        { "cutoff",      "Cutoff",        Group::Filter,   0.75f, 1.0f, false },
        { "resonance",   "Resonance",     Group::Filter,   0.20f, 0.8f, false },
        { "drive",       "Drive",         Group::Filter,   0.10f, 0.7f, false },
        { "key_track",   "Key Track",     Group::Filter,   0.50f, 0.6f, false },
        { "filter_env",  "Filter Env",    Group::Filter,   0.50f, 1.0f, true },

        { "amp_attack",  "Attack",        Group::Envelope, 0.05f, 0.8f, false },
        { "amp_decay",   "Decay",         Group::Envelope, 0.45f, 0.8f, false },
        { "amp_sustain", "Sustain",       Group::Envelope, 0.70f, 0.8f, false },
        { "amp_release", "Release",       Group::Envelope, 0.35f, 0.8f, false },
        { "mod_attack",  "Mod Attack",    Group::Envelope, 0.00f, 0.7f, false },
        { "mod_decay",   "Mod Decay",     Group::Envelope, 0.40f, 0.9f, false },
        { "fm_env",      "FM Env",        Group::Envelope, 0.50f, 0.7f, true },

        { "lfo_rate",    "LFO Rate",      Group::Motion,   0.40f, 0.9f, false },
        { "lfo_shape",   "LFO Shape",     Group::Motion,   0.00f, 0.8f, false },
        { "lfo_filter",  "LFO > Filter",  Group::Motion,   0.00f, 0.6f, false },
        { "lfo_amp",     "LFO > Level",   Group::Motion,   0.00f, 0.4f, false },
        { "lfo_fm",      "LFO > FM",      Group::Motion,   0.00f, 0.5f, false },
        { "spread",      "Stereo Spread", Group::Motion,   0.30f, 0.7f, false },

        { "chorus",      "Chorus",        Group::Space,    0.00f, 0.6f, false },
        { "delay_mix",   "Delay",         Group::Space,    0.00f, 0.5f, false },
        { "delay_time",  "Delay Time",    Group::Space,    0.40f, 0.8f, false },
        { "delay_fb",    "Delay Feedback",Group::Space,    0.35f, 0.7f, false },
        { "reverb_mix",  "Reverb",        Group::Space,    0.15f, 0.6f, false },
        { "reverb_size", "Reverb Size",   Group::Space,    0.50f, 0.8f, false },
    };
    return table[g];
}

using Genome = std::array<float, NumGenes>;

inline Genome defaultGenome()
{
    Genome g {};
    for (int i = 0; i < NumGenes; ++i) g[(size_t) i] = geneInfo(i).def;
    return g;
}

inline float clamp01(float v) { return std::min(1.0f, std::max(0.0f, v)); }

// ---- normalized -> physical mappings (shared by the engine and the UI text) ----
namespace map
{
inline float expRange(float n, float lo, float hi) { return lo * std::pow(hi / lo, clamp01(n)); }
inline float bipolar(float n) { return clamp01(n) * 2.0f - 1.0f; }
inline float bipolarCurve(float n) { const float b = bipolar(n); return b * std::fabs(b); }

// Tonal mode snaps oscillator pitch to musical intervals.
inline float oscSemitones(float n, bool tonal)
{
    if (tonal)
    {
        static const float steps[] = { -24, -19, -17, -12, -7, -5, 0, 3, 4, 5, 7, 12, 15, 19, 24 };
        const int idx = std::min(14, std::max(0, (int) std::lround(clamp01(n) * 14.0f)));
        return steps[idx];
    }
    return (clamp01(n) - 0.5f) * 48.0f;
}
inline float detuneCents(float n) { return n * n * 50.0f; }
inline float pitchEnvSemis(float n) { return bipolarCurve(n) * 48.0f; }
inline float pitchDecaySec(float n) { return expRange(n, 0.002f, 1.5f); }
inline float vibratoSemis(float n) { return n * n * 1.0f; }
inline float cutoffHz(float n) { return 20.0f * std::pow(2.0f, clamp01(n) * 10.0f); }
inline float resonance(float n) { return clamp01(n) * 0.96f; }
inline float driveGain(float n) { return 1.0f + n * n * 15.0f; }
inline float filterEnvOct(float n) { return bipolarCurve(n) * 8.0f; }
inline float attackSec(float n) { return expRange(n, 0.0005f, 6.0f); }
inline float decaySec(float n) { return expRange(n, 0.005f, 10.0f); }
inline float releaseSec(float n) { return expRange(n, 0.005f, 12.0f); }
inline float fmIndex(float n) { return n * n * 8.0f; }
inline float fmEnvIndex(float n) { return bipolarCurve(n) * 8.0f; }
inline float lfoHz(float n) { return expRange(n, 0.05f, 20.0f); }
inline float delayMs(float n) { return expRange(n, 20.0f, 1000.0f); }
inline float delayFeedback(float n) { return clamp01(n) * 0.9f; }
} // namespace map

// Text shown for a gene value (DNA view and host automation).
inline std::string geneText(int g, float n, bool tonal)
{
    char buf[48];
    auto pct = [&](float v) { std::snprintf(buf, sizeof buf, "%d%%", (int) std::lround(v * 100.0f)); };
    auto secs = [&](float s) {
        if (s < 1.0f) std::snprintf(buf, sizeof buf, "%d ms", (int) std::lround(s * 1000.0f));
        else std::snprintf(buf, sizeof buf, "%.2f s", s);
    };
    auto shapeName = [&](float v) {
        static const char* s[] = { "Sine", "Triangle", "Saw", "Square" };
        const float p = clamp01(v) * 3.0f;
        const int i = std::min(3, (int) std::lround(p));
        if (std::fabs(p - (float) i) < 0.08f) std::snprintf(buf, sizeof buf, "%s", s[i]);
        else std::snprintf(buf, sizeof buf, "%s/%s", s[std::min(2, (int) p)], s[std::min(3, (int) p + 1)]);
    };
    switch (g)
    {
        case Osc1Wave: case Osc2Wave: shapeName(n); break;
        case Osc1Pitch: case Osc2Pitch:
        {
            const float s = map::oscSemitones(n, tonal);
            std::snprintf(buf, sizeof buf, "%+.1f st", s);
            break;
        }
        case Detune: std::snprintf(buf, sizeof buf, "%.1f ct", map::detuneCents(n)); break;
        case PitchEnv: std::snprintf(buf, sizeof buf, "%+.1f st", map::pitchEnvSemis(n)); break;
        case PitchDecay: secs(map::pitchDecaySec(n)); break;
        case Vibrato: std::snprintf(buf, sizeof buf, "%.2f st", map::vibratoSemis(n)); break;
        case FilterType:
        {
            const char* t = n < 0.17f ? "Low-pass" : n < 0.5f ? "LP/BP" : n < 0.83f ? "BP/HP" : "High-pass";
            if (std::fabs(n - 0.5f) < 0.06f) t = "Band-pass";
            std::snprintf(buf, sizeof buf, "%s", t);
            break;
        }
        case Cutoff:
        {
            const float hz = map::cutoffHz(n);
            if (hz >= 1000.0f) std::snprintf(buf, sizeof buf, "%.1f kHz", hz / 1000.0f);
            else std::snprintf(buf, sizeof buf, "%d Hz", (int) std::lround(hz));
            break;
        }
        case FilterEnv: std::snprintf(buf, sizeof buf, "%+.1f oct", map::filterEnvOct(n)); break;
        case AmpAttack: case ModAttack: secs(map::attackSec(n)); break;
        case AmpDecay: case ModDecay: secs(map::decaySec(n)); break;
        case AmpRelease: secs(map::releaseSec(n)); break;
        case FmEnv: std::snprintf(buf, sizeof buf, "%+.2f", map::fmEnvIndex(n)); break;
        case FmAmount: std::snprintf(buf, sizeof buf, "%.2f", map::fmIndex(n)); break;
        case LfoRate: std::snprintf(buf, sizeof buf, "%.2f Hz", map::lfoHz(n)); break;
        case LfoShape:
        {
            static const char* s[] = { "Sine", "Triangle", "Square", "Random" };
            std::snprintf(buf, sizeof buf, "%s", s[std::min(3, (int) (clamp01(n) * 4.0f))]);
            break;
        }
        case DelayTime: std::snprintf(buf, sizeof buf, "%d ms", (int) std::lround(map::delayMs(n))); break;
        default: pct(n); break;
    }
    return buf;
}

// Small, fast, deterministic random numbers (the same seed always grows the same branch).
struct Rng
{
    uint64_t s;
    explicit Rng(uint64_t seed = 0x9E3779B97F4A7C15ull) : s(seed ? seed : 0x9E3779B97F4A7C15ull) {}
    uint64_t next()
    {
        s ^= s << 13; s ^= s >> 7; s ^= s << 17;
        return s;
    }
    float uniform() { return (float) ((next() >> 40) * (1.0 / 16777216.0)); }
    float uniform(float lo, float hi) { return lo + (hi - lo) * uniform(); }
    float gaussian()
    {
        float u1 = std::max(1.0e-7f, uniform());
        float u2 = uniform();
        return std::sqrt(-2.0f * std::log(u1)) * std::cos(6.2831853f * u2);
    }
    int below(int n) { return (int) (next() % (uint64_t) std::max(1, n)); }
};
} // namespace seed
