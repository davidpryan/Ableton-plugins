#include "Parameters.h"

namespace gv
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using API = juce::AudioParameterInt;
using PID = juce::ParameterID;
using NR  = juce::NormalisableRange<float>;

static constexpr int kVersion = 1;

static juce::AudioParameterFloatAttributes pct()
{
    return juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; })
        .withValueFromStringFunction ([] (const juce::String& s) { return s.retainCharacters ("-0123456789.").getFloatValue(); });
}
static juce::AudioParameterFloatAttributes semis()
{
    return juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int)
        {
            auto r = std::abs (v - std::round (v)) < 0.005f ? juce::String (juce::roundToInt (v)) : juce::String (v, 2);
            return (v > 0.004f ? "+" : "") + r + " st";
        })
        .withValueFromStringFunction ([] (const juce::String& s) { return s.retainCharacters ("-0123456789.").getFloatValue(); });
}
static juce::AudioParameterFloatAttributes unit (const juce::String& u, int decimals)
{
    return juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction ([u, decimals] (float v, int) { return juce::String (v, decimals) + " " + u; })
        .withValueFromStringFunction ([] (const juce::String& s) { return s.retainCharacters ("-0123456789.").getFloatValue(); });
}
static juce::AudioParameterFloatAttributes hz()
{
    return juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int)
        {
            return v >= 1000.0f ? juce::String (v / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (v)) + " Hz";
        })
        .withValueFromStringFunction ([] (const juce::String& s)
        {
            auto f = s.retainCharacters ("0123456789.").getFloatValue();
            return s.containsIgnoreCase ("k") ? f * 1000.0f : f;
        });
}

static NR skewed (float lo, float hi, float centre)
{
    NR r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto add = [&p] (auto* param) { p.emplace_back (param); };

    // ---- First 8: what Live / Push shows first ----
    add (new APF (PID { pid::pitch, kVersion }, "Pitch", NR (-24.0f, 24.0f, 0.01f), 0.0f, semis()));
    add (new APF (PID { pid::formant, kVersion }, "Formant", NR (-12.0f, 12.0f, 0.01f), 0.0f, semis()));
    add (new APF (PID { pid::mix, kVersion }, "Mix", NR (0.0f, 100.0f, 0.1f), 100.0f, pct()));
    add (new APC (PID { pid::mode, kVersion }, "Mode", modeNames(), 0));
    add (new APF (PID { pid::drive, kVersion }, "Drive", NR (0.0f, 100.0f, 0.1f), 0.0f, pct()));
    add (new APF (PID { pid::octDown, kVersion }, "Octave Down", NR (0.0f, 100.0f, 0.1f), 0.0f, pct()));
    add (new APF (PID { pid::octUp, kVersion }, "Octave Up", NR (0.0f, 100.0f, 0.1f), 0.0f, pct()));
    add (new APB (PID { pid::freeze, kVersion }, "Freeze", false));

    // ---- Pitch ----
    add (new APB (PID { pid::pitchSnap, kVersion }, "Pitch Snap", true));
    add (new APB (PID { pid::link, kVersion }, "Formant Link", false));
    add (new APC (PID { pid::key, kVersion }, "Key", keyNames(), 0));
    add (new APC (PID { pid::scale, kVersion }, "Scale", scaleNames(), 0));
    add (new APF (PID { pid::retune, kVersion }, "Retune Speed", skewed (0.0f, 500.0f, 60.0f), 20.0f, unit ("ms", 0)));
    add (new APF (PID { pid::glide, kVersion }, "Glide", skewed (0.0f, 1000.0f, 120.0f), 0.0f, unit ("ms", 0)));
    add (new API (PID { pid::robotNote, kVersion }, "Robot Note", 24, 96, 48,
                  juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                  { return juce::MidiMessage::getMidiNoteName (v, true, true, 3); })));
    add (new APC (PID { pid::range, kVersion }, "Tracking Range", rangeNames(), 1));
    add (new APF (PID { pid::sensitivity, kVersion }, "Sensitivity", NR (0.0f, 100.0f, 0.1f), 50.0f, pct()));
    add (new APB (PID { pid::midiLatch, kVersion }, "MIDI Latch", false));

    // ---- Harmony ----
    auto steps = juce::AudioParameterIntAttributes().withStringFromValueFunction ([] (int v, int)
                 { return v == 0 ? juce::String ("Unison") : (v > 0 ? "+" : "") + juce::String (v); });
    add (new API (PID { pid::harm1, kVersion }, "Harmony 1 Interval", -14, 14, 2, steps));
    add (new APF (PID { pid::harm1Level, kVersion }, "Harmony 1 Level", NR (0.0f, 100.0f, 0.1f), 0.0f, pct()));
    add (new API (PID { pid::harm2, kVersion }, "Harmony 2 Interval", -14, 14, 4, steps));
    add (new APF (PID { pid::harm2Level, kVersion }, "Harmony 2 Level", NR (0.0f, 100.0f, 0.1f), 0.0f, pct()));
    add (new APF (PID { pid::humanize, kVersion }, "Humanize", NR (0.0f, 100.0f, 0.1f), 30.0f, pct()));
    add (new APF (PID { pid::width, kVersion }, "Width", NR (0.0f, 100.0f, 0.1f), 60.0f, pct()));

    // ---- Character ----
    add (new APF (PID { pid::alpha, kVersion }, "Alpha", NR (-100.0f, 100.0f, 0.1f), 0.0f, pct()));
    add (new APF (PID { pid::bend, kVersion }, "Bend", NR (0.0f, 100.0f, 0.1f), 0.0f, pct()));
    add (new APF (PID { pid::harmonics, kVersion }, "Harmonics", NR (-100.0f, 100.0f, 0.1f), 0.0f, pct()));
    add (new APC (PID { pid::freezeLen, kVersion }, "Freeze Length", freezeLenNames(), 3));

    // ---- Output ----
    add (new APF (PID { pid::lowCut, kVersion }, "Low Cut", skewed (20.0f, 1000.0f, 150.0f), 20.0f, hz()));
    add (new APF (PID { pid::highCut, kVersion }, "High Cut", skewed (1000.0f, 20000.0f, 6000.0f), 20000.0f, hz()));
    add (new APF (PID { pid::reverb, kVersion }, "Reverb", NR (0.0f, 100.0f, 0.1f), 0.0f, pct()));
    add (new APF (PID { pid::reverbSize, kVersion }, "Reverb Size", NR (0.0f, 100.0f, 0.1f), 50.0f, pct()));
    add (new APF (PID { pid::output, kVersion }, "Output", NR (-24.0f, 12.0f, 0.1f), 0.0f, unit ("dB", 1)));

    // ---- Morph ----
    add (new APF (PID { pid::morph, kVersion }, "Morph", NR (0.0f, 100.0f, 0.1f), 0.0f, pct()));
    add (new APB (PID { pid::morphOn, kVersion }, "Morph Enable", false));

    // ---- Wave 2 (appended: never reorder, existing sessions keep their automation) ----
    add (new APC (PID { pid::harmChord, kVersion }, "Harmonizer Chord", harmChordNames(), 0));
    add (new APB (PID { pid::harmLeadSnap, kVersion }, "Harmonizer Lead Snap", true));
    add (new APF (PID { pid::harmFormant, kVersion }, "Harmony Formant", NR (-12.0f, 12.0f, 0.01f), 0.0f, semis()));

    add (new APF (PID { pid::hyper, kVersion }, "Hyper", NR (0.0f, 100.0f, 0.1f), 0.0f, pct()));
    add (new APF (PID { pid::hyperCrush, kVersion }, "Hyper Crush", NR (0.0f, 100.0f, 0.1f), 50.0f, pct()));
    add (new APF (PID { pid::hyperShine, kVersion }, "Hyper Shine", NR (0.0f, 100.0f, 0.1f), 50.0f, pct()));
    add (new APF (PID { pid::hyperSmash, kVersion }, "Hyper Smash", NR (0.0f, 100.0f, 0.1f), 50.0f, pct()));
    add (new APB (PID { pid::hyperSnap, kVersion }, "Hyper Hard Tune", false));

    add (new APB (PID { pid::riser, kVersion }, "Riser", false));
    add (new APC (PID { pid::riserLen, kVersion }, "Riser Length", riserLenNames(), 2));
    add (new APF (PID { pid::riserDepth, kVersion }, "Riser Depth", NR (-24.0f, 24.0f, 0.1f), 12.0f, semis()));
    add (new APF (PID { pid::riserCurve, kVersion }, "Riser Curve", NR (-100.0f, 100.0f, 0.1f), 0.0f, pct()));
    add (new APF (PID { pid::riserSwell, kVersion }, "Riser Swell", NR (0.0f, 100.0f, 0.1f), 50.0f, pct()));

    return { p.begin(), p.end() };
}

const juce::StringArray& morphableParamIDs()
{
    static const juce::StringArray ids { pid::pitch, pid::formant, pid::mix, pid::drive, pid::octDown, pid::octUp,
                                         pid::retune, pid::glide, pid::harm1Level, pid::harm2Level, pid::humanize,
                                         pid::width, pid::alpha, pid::bend, pid::harmonics, pid::lowCut, pid::highCut,
                                         pid::reverb, pid::reverbSize, pid::output,
                                         pid::harmFormant, pid::hyper, pid::hyperCrush, pid::hyperShine, pid::hyperSmash };
    return ids;
}
} // namespace gv
