#pragma once
// JUCE-free parameter table for Chip Synth. The processor builds its APVTS layout from this table;
// the presets and the tests check against it, so ids, ranges and defaults live in one place.
#include <cmath>
#include <cstring>
#include <vector>

namespace cs
{
enum class Kind { Float, Choice, Bool };

struct ParamSpec
{
    const char* id;
    const char* name;
    Kind kind;
    float min, max, def;
    float centre;         // > 0: skew the range so this value sits mid-travel
    const char* label;    // unit
    const char* choices;  // '|' separated (Choice only)
};

// Indices into the table. The first eight are the ones Live shows first in Configure mode / on Push.
enum P
{
    pWave, pDuty, pPwmDepth, pAttack, pDecay, pSustain, pRelease, pVolume,
    pPwmRate, pSub, pTune, pFine, pAuthentic,
    pSlide, pSlideTime, pVibRate, pVibDepth, pVibDelay,
    pVoices, pGlide,
    pBits, pCrushHz, pTone,
    pArpOn, pArpMode, pArpRate, pArpHz, pArpOct, pArpGate,
    NumParams
};

inline const std::vector<ParamSpec>& paramSpecs()
{
    static const std::vector<ParamSpec> s = {
        { "wave",      "Wave",            Kind::Choice, 0.f,   3.f,     0.f,    0.f,    "",     "Pulse|Triangle|Noise Long|Noise Short" },
        { "duty",      "Duty",            Kind::Float, 0.05f,  0.95f,   0.5f,   0.f,    "duty", nullptr },
        { "pwmdepth",  "PWM Depth",       Kind::Float, 0.f,    1.f,     0.f,    0.f,    "%",    nullptr },
        { "attack",    "Attack",          Kind::Float, 0.5f,   2000.f,  1.f,    50.f,   "ms",   nullptr },
        { "decay",     "Decay",           Kind::Float, 5.f,    4000.f,  250.f,  300.f,  "ms",   nullptr },
        { "sustain",   "Sustain",         Kind::Float, 0.f,    1.f,     0.7f,   0.f,    "%",    nullptr },
        { "release",   "Release",         Kind::Float, 2.f,    4000.f,  60.f,   300.f,  "ms",   nullptr },
        { "volume",    "Volume",          Kind::Float, -36.f,  6.f,     -8.f,   0.f,    "dB",   nullptr },

        { "pwmrate",   "PWM Rate",        Kind::Float, 0.1f,   20.f,    4.f,    3.f,    "Hz",   nullptr },
        { "sub",       "Sub Triangle",    Kind::Float, 0.f,    1.f,     0.f,    0.f,    "%",    nullptr },
        { "tune",      "Tune",            Kind::Float, -24.f,  24.f,    0.f,    0.f,    "st",   nullptr },
        { "fine",      "Fine",            Kind::Float, -100.f, 100.f,   0.f,    0.f,    "ct",   nullptr },
        { "authentic", "Authentic",       Kind::Bool,  0.f,    1.f,     0.f,    0.f,    "",     nullptr },

        { "slide",     "Pitch Slide",     Kind::Float, -24.f,  24.f,    0.f,    0.f,    "st",   nullptr },
        { "slidetime", "Slide Time",      Kind::Float, 5.f,    2000.f,  120.f,  200.f,  "ms",   nullptr },
        { "vibrate",   "Vibrato Rate",    Kind::Float, 0.5f,   14.f,    6.f,    5.f,    "Hz",   nullptr },
        { "vibdepth",  "Vibrato Depth",   Kind::Float, 0.f,    100.f,   0.f,    0.f,    "ct",   nullptr },
        { "vibdelay",  "Vibrato Delay",   Kind::Float, 0.f,    2000.f,  250.f,  300.f,  "ms",   nullptr },

        { "voices",    "Voices",          Kind::Choice, 0.f,   3.f,     2.f,    0.f,    "",     "Mono|2|4|8" },
        { "glide",     "Glide",           Kind::Float, 0.f,    1000.f,  0.f,    100.f,  "ms",   nullptr },

        { "bits",      "Bit Depth",       Kind::Float, 2.f,    16.f,    16.f,   0.f,    "bits", nullptr },
        { "crushhz",   "Sample Rate",     Kind::Float, 2000.f, 48000.f, 48000.f, 12000.f, "Hz", nullptr },
        { "tone",      "Tone",            Kind::Float, 800.f,  20000.f, 20000.f, 5000.f, "Hz",  nullptr },

        { "arpon",     "Arp On",          Kind::Bool,  0.f,    1.f,     0.f,    0.f,    "",     nullptr },
        { "arpmode",   "Arp Mode",        Kind::Choice, 0.f,   5.f,     0.f,    0.f,    "",     "Up|Down|Up/Down|Random|Played|Chord" },
        { "arprate",   "Arp Rate",        Kind::Choice, 0.f,   7.f,     0.f,    0.f,    "",     "Free|1/32|1/16|1/16T|1/8|1/8T|1/4|1/2" },
        { "arphz",     "Arp Speed",       Kind::Float, 2.f,    80.f,    30.f,   20.f,   "Hz",   nullptr },
        { "arpoct",    "Arp Octaves",     Kind::Float, 1.f,    4.f,     1.f,    0.f,    "oct",  nullptr },
        { "arpgate",   "Arp Gate",        Kind::Float, 0.1f,   1.f,     0.8f,   0.f,    "%",    nullptr },
    };
    return s;
}

inline int findParam (const char* id)
{
    const auto& s = paramSpecs();
    for (size_t k = 0; k < s.size(); ++k) if (std::strcmp (s[k].id, id) == 0) return (int) k;
    return -1;
}

inline void defaultValues (float* v)
{
    const auto& s = paramSpecs();
    for (size_t k = 0; k < s.size(); ++k) v[k] = s[k].def;
}

struct Params
{
    int wave = 0; float duty = 0.5f, pwmDepth = 0, attackMs = 1, decayMs = 250, sustain = 0.7f, releaseMs = 60, volumeDb = -8;
    float pwmRate = 4, sub = 0, tune = 0, fine = 0; bool authentic = false;
    float slide = 0, slideMs = 120, vibRate = 6, vibCents = 0, vibDelayMs = 250;
    int voices = 2; float glideMs = 0;
    float bits = 16, crushHz = 48000, toneHz = 20000;
    bool arpOn = false; int arpMode = 0, arpRate = 0; float arpHz = 30; int arpOct = 1; float arpGate = 0.8f;
};

inline Params paramsFromValues (const float* v)
{
    auto i = [v] (int k) { return (int) std::lround (v[k]); };
    Params p;
    p.wave = i (pWave); p.duty = v[pDuty]; p.pwmDepth = v[pPwmDepth];
    p.attackMs = v[pAttack]; p.decayMs = v[pDecay]; p.sustain = v[pSustain]; p.releaseMs = v[pRelease]; p.volumeDb = v[pVolume];
    p.pwmRate = v[pPwmRate]; p.sub = v[pSub]; p.tune = (float) i (pTune); p.fine = v[pFine]; p.authentic = v[pAuthentic] > 0.5f;
    p.slide = v[pSlide]; p.slideMs = v[pSlideTime]; p.vibRate = v[pVibRate]; p.vibCents = v[pVibDepth]; p.vibDelayMs = v[pVibDelay];
    p.voices = i (pVoices); p.glideMs = v[pGlide];
    p.bits = (float) i (pBits); p.crushHz = v[pCrushHz]; p.toneHz = v[pTone];
    p.arpOn = v[pArpOn] > 0.5f; p.arpMode = i (pArpMode); p.arpRate = i (pArpRate); p.arpHz = v[pArpHz];
    p.arpOct = i (pArpOct); p.arpGate = v[pArpGate];
    return p;
}
} // namespace cs
