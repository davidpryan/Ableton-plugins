#pragma once
// Vocal Suite parameter IDs, ranges and defaults.
// NEVER rename or remove an ID after release: Live stores automation and state by ID.
// The first 8 parameters in createLayout() are the ones Live and Push show first.

#include <juce_audio_processors/juce_audio_processors.h>

namespace vs
{
namespace pid
{
    // --- First 8: the Push / Configure slots ---
    inline constexpr const char* retune     = "retune";      // 0..400 ms
    inline constexpr const char* comp       = "comp";        // 0..100 % peak reduction
    inline constexpr const char* deess      = "deess";       // 0..100 %
    inline constexpr const char* warmth     = "warmth";      // 0..100 %
    inline constexpr const char* air        = "air";         // 0..100 %
    inline constexpr const char* dbl        = "dbl";         // 0..100 % doubles level
    inline constexpr const char* plate      = "plate";       // 0..100 % plate reverb
    inline constexpr const char* mix        = "mix";         // 0..100 % dry/wet

    // --- Tune ---
    inline constexpr const char* tuneOn     = "tuneOn";
    inline constexpr const char* tuneMode   = "tuneMode";    // Scale, MIDI
    inline constexpr const char* key        = "key";
    inline constexpr const char* scale      = "scale";
    inline constexpr const char* tuneAmount = "tuneAmount";  // 0..100 %
    inline constexpr const char* flex       = "flex";        // 0..50 cents
    inline constexpr const char* formant    = "formant";     // -12..+12 st
    inline constexpr const char* range      = "range";       // Low, Mid, High, Wide
    inline constexpr const char* sensitivity= "sensitivity"; // 0..100 %
    inline constexpr const char* midiLatch  = "midiLatch";

    // --- Halo ---
    inline constexpr const char* harm1      = "harm1";       // scale steps
    inline constexpr const char* harm1Level = "harm1Level";
    inline constexpr const char* harm2      = "harm2";
    inline constexpr const char* harm2Level = "harm2Level";
    inline constexpr const char* humanize   = "humanize";
    inline constexpr const char* width      = "width";
    inline constexpr const char* dblSpread  = "dblSpread";
    inline constexpr const char* dblDrift   = "dblDrift";

    // --- Voice chain ---
    inline constexpr const char* input      = "input";       // -12..+12 dB
    inline constexpr const char* lowCut     = "lowCut";      // 20..400 Hz
    inline constexpr const char* compGain   = "compGain";    // 0..18 dB
    inline constexpr const char* limitMode  = "limitMode";
    inline constexpr const char* essFreq    = "essFreq";     // 4..10 kHz
    inline constexpr const char* mud        = "mud";
    inline constexpr const char* presence   = "presence";

    // --- Space ---
    inline constexpr const char* delayMix   = "delayMix";
    inline constexpr const char* delayTime  = "delayTime";   // 1/16, 1/8, 1/8 dotted, 1/4
    inline constexpr const char* delayFb    = "delayFb";
    inline constexpr const char* decay      = "decay";
    inline constexpr const char* preDelay   = "preDelay";    // 0..100 ms
    inline constexpr const char* duck       = "duck";

    inline constexpr const char* output     = "output";      // -24..+12 dB

    // --- Wave 2: vocal rider, MIDI harmony engine, ad-lib and sheen chains (appended, never reordered) ---
    inline constexpr const char* riderOn     = "riderOn";
    inline constexpr const char* riderTarget = "riderTarget"; // -30..-10 dB
    inline constexpr const char* riderRange  = "riderRange";  // 0..15 dB
    inline constexpr const char* riderSpeed  = "riderSpeed";  // 0..100 %
    inline constexpr const char* riderGate   = "riderGate";   // -70..-30 dB

    inline constexpr const char* harmSource  = "harmSource";  // Scale, MIDI Chord
    inline constexpr const char* harmVoicing = "harmVoicing"; // Above, Below, Spread, Closest
    inline constexpr const char* harm3Level  = "harm3Level";
    inline constexpr const char* harm4Level  = "harm4Level";

    inline constexpr const char* adlib       = "adlib";       // 0..100 % bus level
    inline constexpr const char* adlibStyle  = "adlibStyle";  // Phone, Radio, Bright, Dark
    inline constexpr const char* adlibTone   = "adlibTone";
    inline constexpr const char* adlibGrit   = "adlibGrit";
    inline constexpr const char* adlibThrow  = "adlibThrow";  // delay note value
    inline constexpr const char* adlibFb     = "adlibFb";
    inline constexpr const char* adlibWidth  = "adlibWidth";
    inline constexpr const char* adlibDuck   = "adlibDuck";

    inline constexpr const char* sheen        = "sheen";
    inline constexpr const char* sheenFreq    = "sheenFreq";   // 2..12 kHz
    inline constexpr const char* sheenShimmer = "sheenShimmer";
} // namespace pid

inline const juce::StringArray& keyNames()
{
    static const juce::StringArray s { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return s;
}
// Must match vs::dsp::scaleTable() order in dsp/Scales.h
inline const juce::StringArray& scaleNames()
{
    static const juce::StringArray s { "Chromatic", "Major", "Minor", "Harmonic Minor", "Dorian",
                                       "Phrygian", "Lydian", "Mixolydian", "Major Pentatonic",
                                       "Minor Pentatonic", "Blues" };
    return s;
}
inline const juce::StringArray& modeNames()  { static const juce::StringArray s { "Scale", "MIDI" }; return s; }
inline const juce::StringArray& rangeNames() { static const juce::StringArray s { "Low", "Mid", "High", "Wide" }; return s; }
inline const juce::StringArray& harmSourceNames()  { static const juce::StringArray s { "Scale", "MIDI Chord" }; return s; }
inline const juce::StringArray& harmVoicingNames() { static const juce::StringArray s { "Above", "Below", "Spread", "Closest" }; return s; }
inline const juce::StringArray& adlibStyleNames()  { static const juce::StringArray s { "Phone", "Radio", "Bright", "Dark" }; return s; }
inline const juce::StringArray& delayNames() { static const juce::StringArray s { "1/16", "1/8", "1/8 dotted", "1/4" }; return s; }
inline float delayBeats (int index)
{
    static const float b[] = { 0.25f, 0.5f, 0.75f, 1.0f };
    return b[juce::jlimit (0, 3, index)];
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// Plain-English description of every parameter ("Explain" footer and tooltips).
juce::String getHelpText (const juce::String& paramID);
juce::String getHelpTitle (const juce::String& paramID);
} // namespace vs
