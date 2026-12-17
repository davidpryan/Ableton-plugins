#pragma once
// Ghost Voice parameter IDs, ranges and defaults.
// NEVER rename or remove an ID after release: Live stores automation and state by ID.
// The first 8 parameters in createLayout() are the ones Live/Push shows first.

#include <juce_audio_processors/juce_audio_processors.h>

namespace gv
{
namespace pid
{
    // --- Core (first 8 = Push / Configure slots) ---
    inline constexpr const char* pitch      = "pitch";       // -24..+24 st
    inline constexpr const char* formant    = "formant";     // -12..+12 st
    inline constexpr const char* mix        = "mix";         // 0..100 %
    inline constexpr const char* mode       = "mode";        // Transpose, Quantize, Robot, MIDI
    inline constexpr const char* drive      = "drive";       // 0..100 %
    inline constexpr const char* octDown    = "octDown";     // 0..100 %  (-1 oct layer)
    inline constexpr const char* octUp      = "octUp";       // 0..100 %  (+1 oct layer)
    inline constexpr const char* freeze     = "freeze";      // bool

    // --- Pitch section ---
    inline constexpr const char* pitchSnap  = "pitchSnap";   // bool, snap Pitch knob to semitones
    inline constexpr const char* link       = "link";        // bool, formant follows pitch
    inline constexpr const char* key        = "key";         // C..B
    inline constexpr const char* scale      = "scale";       // see scaleNames()
    inline constexpr const char* retune     = "retune";      // 0..500 ms (Quantize/MIDI speed)
    inline constexpr const char* glide      = "glide";       // 0..1000 ms (Robot/MIDI portamento)
    inline constexpr const char* robotNote  = "robotNote";   // MIDI note 24..96
    inline constexpr const char* range      = "range";       // Low, Mid, High, Wide (tracking range)
    inline constexpr const char* sensitivity= "sensitivity"; // 0..100 %, voicing detection
    inline constexpr const char* midiLatch  = "midiLatch";   // bool, MIDI mode holds last note after release

    // --- Harmony section (VT-4 style) ---
    inline constexpr const char* harm1      = "harm1";       // -14..+14 scale steps (semitones if Chromatic)
    inline constexpr const char* harm1Level = "harm1Level";  // 0..100 %
    inline constexpr const char* harm2      = "harm2";
    inline constexpr const char* harm2Level = "harm2Level";
    inline constexpr const char* humanize   = "humanize";    // 0..100 % pitch/formant drift on extra voices
    inline constexpr const char* width      = "width";       // 0..100 % stereo spread of extra voices

    // --- Character section (Manipulator style) ---
    inline constexpr const char* alpha      = "alpha";       // -100..+100 % non-linear formant warp
    inline constexpr const char* bend       = "bend";        // 0..100 % inharmonic dispersion
    inline constexpr const char* harmonics  = "harmonics";   // -100 (odd) .. +100 (even) %
    inline constexpr const char* freezeLen  = "freezeLen";   // 1/32 .. 1 bar

    // --- Output section ---
    inline constexpr const char* lowCut     = "lowCut";      // 20..1000 Hz (wet)
    inline constexpr const char* highCut    = "highCut";     // 1k..20k Hz (wet)
    inline constexpr const char* reverb     = "reverb";      // 0..100 %
    inline constexpr const char* reverbSize = "reverbSize";  // 0..100 %
    inline constexpr const char* output     = "output";      // -24..+12 dB

    // --- Morph (Manipulator style A/B morphing) ---
    inline constexpr const char* morph      = "morph";       // 0..100 % (A -> B)
    inline constexpr const char* morphOn    = "morphOn";     // bool

    // --- Wave 2: Harmonizer mode ---
    inline constexpr const char* harmChord  = "harmChord";   // chord shape for the two harmony voices (Custom = Layers tab intervals)
    inline constexpr const char* harmLeadSnap = "harmLeadSnap"; // bool, lead snaps to Key/Scale in Harmonizer mode
    inline constexpr const char* harmFormant = "harmFormant"; // -12..+12 st, formant offset for the harmony voices

    // --- Wave 2: Hyper chain (hyperpop vocal finish) ---
    inline constexpr const char* hyper      = "hyper";       // 0..100 % master amount (0 = bypass)
    inline constexpr const char* hyperCrush = "hyperCrush";  // 0..100 % sample-rate + bit reduction
    inline constexpr const char* hyperShine = "hyperShine";  // 0..100 % saturated top-end exciter
    inline constexpr const char* hyperSmash = "hyperSmash";  // 0..100 % hard compression / clip
    inline constexpr const char* hyperSnap  = "hyperSnap";   // bool, hard-tune: Retune = 0 in Quantize and Harmonizer

    // --- Wave 2: Pitch riser swells ---
    inline constexpr const char* riser      = "riser";       // bool, hold to sweep up (release to drop back)
    inline constexpr const char* riserLen   = "riserLen";    // ramp length, 1 beat .. 8 bars
    inline constexpr const char* riserDepth = "riserDepth";  // -24..+24 st reached at the top
    inline constexpr const char* riserCurve = "riserCurve";  // -100..+100 % (fast start .. late jump)
    inline constexpr const char* riserSwell = "riserSwell";  // 0..100 % reverb, drive, hyper and harmonies opening up
} // namespace pid

enum class Mode { Transpose = 0, Quantize, Robot, Midi, Harmonizer };

inline const juce::StringArray& modeNames()
{
    static const juce::StringArray s { "Transpose", "Quantize", "Robot", "MIDI", "Harmonizer" };
    return s;
}
inline const juce::StringArray& keyNames()
{
    static const juce::StringArray s { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return s;
}
// Must match gv::dsp::scaleTable() order in dsp/Scales.h
inline const juce::StringArray& scaleNames()
{
    static const juce::StringArray s { "Chromatic", "Major", "Minor", "Harmonic Minor", "Dorian",
                                       "Phrygian", "Lydian", "Mixolydian", "Major Pentatonic",
                                       "Minor Pentatonic", "Blues" };
    return s;
}
inline const juce::StringArray& rangeNames()
{
    static const juce::StringArray s { "Low", "Mid", "High", "Wide" };
    return s;
}
inline const juce::StringArray& freezeLenNames()
{
    static const juce::StringArray s { "1/32", "1/16", "1/8", "1/4", "1/2", "1 Bar" };
    return s;
}
// Length of each freezeLen choice in quarter-note beats.
inline float freezeLenBeats (int index)
{
    static const float b[] = { 0.125f, 0.25f, 0.5f, 1.0f, 2.0f, 4.0f };
    return b[juce::jlimit (0, 5, index)];
}

inline const juce::StringArray& harmChordNames()
{
    static const juce::StringArray s { "Custom", "Triad Up", "Triad Down", "Open Triad", "Fifths", "Sixths", "Octaves", "Sixth Stack" };
    return s;
}
// Scale-step intervals for the two harmony voices of each chord (index 0 = Custom, unused).
inline void harmChordSteps (int chord, int& h1, int& h2)
{
    static const int t[][2] = { { 2, 4 }, { 2, 4 }, { -2, -4 }, { 2, -3 }, { 4, -3 }, { 5, -2 }, { 7, -7 }, { 2, 5 } };
    const int i = juce::jlimit (0, 7, chord);
    h1 = t[i][0]; h2 = t[i][1];
}
inline const juce::StringArray& riserLenNames()
{
    static const juce::StringArray s { "1 Beat", "2 Beats", "1 Bar", "2 Bars", "4 Bars", "8 Bars" };
    return s;
}
inline float riserLenBeats (int index)
{
    static const float b[] = { 1.0f, 2.0f, 4.0f, 8.0f, 16.0f, 32.0f };
    return b[juce::jlimit (0, 5, index)];
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// Parameters that take part in A/B morphing (continuous ones only).
const juce::StringArray& morphableParamIDs();

} // namespace gv
