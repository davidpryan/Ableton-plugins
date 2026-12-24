#pragma once
// Parameter table shared by the engine, the plug-in (APVTS) and the factory presets.
// JUCE-free so the engine tests can check presets against it.

#include <array>
#include <cstddef>

namespace vm
{
enum class PType { Float, Int, Choice, Bool };

struct ParamInfo
{
    const char* id;
    const char* name;
    PType type;
    float min, max, def;
    const char* unit;       // shown after the value ("" for none)
    float skewCentre;       // value at the middle of the knob travel (0 = linear)
    const char* const* choices;
    int numChoices;
};

enum ParamIndex
{
    P_Mode, P_Carrier, P_Wave, P_Voices, P_Detune, P_Octave, P_Glide, P_Attack, P_Release, P_Noise,
    P_Key, P_Scale, P_Chord,
    P_Bands, P_Formant, P_EnvAttack, P_EnvRelease, P_Emphasis, P_BandWidth, P_Sibilance,
    P_Vowel, P_VowelMix, P_Hold, P_Stack, P_StackLevel, P_Vibrato, P_Ensemble, P_Width,
    P_Freeze, P_Dry, P_Output,
    NumParams
};

inline constexpr const char* kModeNames[] = { "Vocoder", "Talkbox", "Choir" };
inline constexpr const char* kCarrierNames[] = { "MIDI synth", "Follow voice", "Sidechain" };
inline constexpr const char* kWaveNames[] = { "Saw", "Square", "Buzz", "Hybrid" };
inline constexpr const char* kKeyNames[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
inline constexpr const char* kScaleNames[] = { "Chromatic", "Major", "Minor", "Harmonic minor", "Dorian", "Phrygian",
                                               "Lydian", "Mixolydian", "Major pentatonic", "Minor pentatonic", "Blues" };
inline constexpr const char* kChordNames[] = { "Single", "Octave", "Fifth", "Triad", "Seventh", "Ninth" };
inline constexpr const char* kVowelNames[] = { "A", "E", "I", "O", "U" };
inline constexpr const char* kStackNames[] = { "Off", "Octave up", "Octave down", "Both octaves", "Fifth", "Octave + fifth" };

enum Mode { ModeVocoder = 0, ModeTalkbox, ModeChoir };
enum Carrier { CarrierMidi = 0, CarrierFollow, CarrierSidechain };

inline const std::array<ParamInfo, NumParams>& paramTable()
{
    static const std::array<ParamInfo, NumParams> t { {
        { "mode",      "Mode",          PType::Choice, 0, 2, 0, "", 0, kModeNames, 3 },
        { "carrier",   "Carrier",       PType::Choice, 0, 2, 0, "", 0, kCarrierNames, 3 },
        { "wave",      "Wave",          PType::Choice, 0, 3, 0, "", 0, kWaveNames, 4 },
        { "voices",    "Unison",        PType::Int,    1, 8, 2, "", 0, nullptr, 0 },
        { "detune",    "Detune",        PType::Float,  0, 50, 12, "ct", 0, nullptr, 0 },
        { "octave",    "Octave",        PType::Int,   -2, 2, 0, "", 0, nullptr, 0 },
        { "glide",     "Glide",         PType::Float,  0, 1000, 0, "ms", 150, nullptr, 0 },
        { "attack",    "Attack",        PType::Float,  1, 2000, 8, "ms", 150, nullptr, 0 },
        { "release",   "Release",       PType::Float,  5, 4000, 180, "ms", 400, nullptr, 0 },
        { "noise",     "Noise",         PType::Float,  0, 1, 0.05f, "", 0, nullptr, 0 },
        { "key",       "Key",           PType::Choice, 0, 11, 0, "", 0, kKeyNames, 12 },
        { "scale",     "Scale",         PType::Choice, 0, 10, 2, "", 0, kScaleNames, 11 },
        { "chord",     "Chord",         PType::Choice, 0, 5, 3, "", 0, kChordNames, 6 },
        { "bands",     "Bands",         PType::Int,    8, 40, 20, "", 0, nullptr, 0 },
        { "formant",   "Formant",       PType::Float, -12, 12, 0, "st", 0, nullptr, 0 },
        { "envattack", "Env Attack",    PType::Float,  0.5f, 100, 4, "ms", 10, nullptr, 0 },
        { "envrelease","Env Release",   PType::Float,  5, 500, 40, "ms", 60, nullptr, 0 },
        { "emphasis",  "Emphasis",      PType::Float,  0, 1, 0.5f, "", 0, nullptr, 0 },
        { "bandwidth", "Band Width",    PType::Float,  0, 1, 0.5f, "", 0, nullptr, 0 },
        { "sibilance", "Sibilance",     PType::Float,  0, 1, 0.35f, "", 0, nullptr, 0 },
        { "vowel",     "Vowel",         PType::Float,  0, 4, 0, "", 0, nullptr, 0 },
        { "vowelmix",  "Vowel Mix",     PType::Float,  0, 1, 0.3f, "", 0, nullptr, 0 },
        { "hold",      "Vowel Hold",    PType::Bool,   0, 1, 1, "", 0, nullptr, 0 },
        { "stack",     "Stack",         PType::Choice, 0, 5, 0, "", 0, kStackNames, 6 },
        { "stacklevel","Stack Level",   PType::Float,  0, 1, 0.6f, "", 0, nullptr, 0 },
        { "vibrato",   "Vibrato",       PType::Float,  0, 1, 0.15f, "", 0, nullptr, 0 },
        { "ensemble",  "Ensemble",      PType::Float,  0, 1, 0.2f, "", 0, nullptr, 0 },
        { "width",     "Width",         PType::Float,  0, 1, 0.6f, "", 0, nullptr, 0 },
        { "freeze",    "Freeze",        PType::Bool,   0, 1, 0, "", 0, nullptr, 0 },
        { "dry",       "Dry Voice",     PType::Float,  0, 1, 0, "", 0, nullptr, 0 },
        { "output",    "Output",        PType::Float, -24, 12, 0, "dB", 0, nullptr, 0 },
    } };
    return t;
}

// Values for every parameter, in plain units, indexed by ParamIndex.
using ParamValues = std::array<float, NumParams>;

inline ParamValues defaultParamValues()
{
    ParamValues v {};
    for (size_t i = 0; i < NumParams; ++i) v[i] = paramTable()[i].def;
    return v;
}
} // namespace vm
