#include "Parameters.h"

namespace vs
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using PID = juce::ParameterID;
using NR  = juce::NormalisableRange<float>;

static constexpr int kVersion = 1;

static juce::AudioParameterFloatAttributes pct()
{
    return juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; })
        .withValueFromStringFunction ([] (const juce::String& s) { return s.retainCharacters ("-0123456789.").getFloatValue(); });
}
static juce::AudioParameterFloatAttributes unit (const juce::String& u, int decimals)
{
    return juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction ([u, decimals] (float v, int) { return juce::String (v, decimals) + " " + u; })
        .withValueFromStringFunction ([] (const juce::String& s) { return s.retainCharacters ("-0123456789.").getFloatValue(); });
}
static juce::AudioParameterFloatAttributes steps()
{
    return juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction ([] (float v, int)
        {
            const int i = juce::roundToInt (v);
            return (i > 0 ? "+" : "") + juce::String (i);
        })
        .withValueFromStringFunction ([] (const juce::String& s) { return s.retainCharacters ("-0123456789").getFloatValue(); });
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
static NR skewed (float lo, float hi, float centre, float step = 0.0f)
{
    NR r (lo, hi, step);
    r.setSkewForCentre (centre);
    return r;
}

juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> p;
    auto add = [&p] (auto* param) { p.emplace_back (param); };
    auto percent = [&] (const char* id, const char* name, float def)
    {
        add (new APF (PID { id, kVersion }, name, NR (0.0f, 100.0f, 0.1f), def, pct()));
    };

    // ---- first 8 (Push) ----
    add (new APF (PID { pid::retune, kVersion }, "Retune Speed", skewed (0.0f, 400.0f, 60.0f, 0.1f), 25.0f, unit ("ms", 0)));
    percent (pid::comp, "Compress", 40.0f);
    percent (pid::deess, "De-ess", 30.0f);
    percent (pid::warmth, "Warmth", 25.0f);
    percent (pid::air, "Air", 30.0f);
    percent (pid::dbl, "Double", 0.0f);
    percent (pid::plate, "Plate", 20.0f);
    percent (pid::mix, "Mix", 100.0f);

    // ---- Tune ----
    add (new APB (PID { pid::tuneOn, kVersion }, "Tune On", false));
    add (new APC (PID { pid::tuneMode, kVersion }, "Tune Mode", modeNames(), 0));
    add (new APC (PID { pid::key, kVersion }, "Key", keyNames(), 0));
    add (new APC (PID { pid::scale, kVersion }, "Scale", scaleNames(), 1));
    percent (pid::tuneAmount, "Tune Amount", 100.0f);
    add (new APF (PID { pid::flex, kVersion }, "Flex-Tune", NR (0.0f, 50.0f, 1.0f), 0.0f, unit ("cents", 0)));
    add (new APF (PID { pid::formant, kVersion }, "Formant", NR (-12.0f, 12.0f, 0.1f), 0.0f, unit ("st", 1)));
    add (new APC (PID { pid::range, kVersion }, "Voice Range", rangeNames(), 1));
    percent (pid::sensitivity, "Sensitivity", 50.0f);
    add (new APB (PID { pid::midiLatch, kVersion }, "MIDI Latch", false));

    // ---- Halo ----
    add (new APF (PID { pid::harm1, kVersion }, "Harmony 1 Interval", NR (-14.0f, 14.0f, 1.0f), 2.0f, steps()));
    percent (pid::harm1Level, "Harmony 1 Level", 0.0f);
    add (new APF (PID { pid::harm2, kVersion }, "Harmony 2 Interval", NR (-14.0f, 14.0f, 1.0f), 4.0f, steps()));
    percent (pid::harm2Level, "Harmony 2 Level", 0.0f);
    percent (pid::humanize, "Humanize", 30.0f);
    percent (pid::width, "Harmony Width", 60.0f);
    percent (pid::dblSpread, "Double Spread", 70.0f);
    percent (pid::dblDrift, "Double Drift", 40.0f);

    // ---- Voice chain ----
    add (new APF (PID { pid::input, kVersion }, "Input", NR (-12.0f, 12.0f, 0.1f), 0.0f, unit ("dB", 1)));
    add (new APF (PID { pid::lowCut, kVersion }, "Low Cut", skewed (20.0f, 400.0f, 90.0f, 1.0f), 80.0f, hz()));
    add (new APF (PID { pid::compGain, kVersion }, "Compress Gain", NR (0.0f, 18.0f, 0.1f), 0.0f, unit ("dB", 1)));
    add (new APB (PID { pid::limitMode, kVersion }, "Limit Mode", false));
    add (new APF (PID { pid::essFreq, kVersion }, "De-ess Frequency", skewed (4000.0f, 10000.0f, 6800.0f, 10.0f), 7000.0f, hz()));
    percent (pid::mud, "Mud Cut", 0.0f);
    percent (pid::presence, "Presence", 0.0f);

    // ---- Space ----
    percent (pid::delayMix, "Delay", 0.0f);
    add (new APC (PID { pid::delayTime, kVersion }, "Delay Time", delayNames(), 1));
    add (new APF (PID { pid::delayFb, kVersion }, "Delay Feedback", NR (0.0f, 92.0f, 0.1f), 35.0f, pct()));
    percent (pid::decay, "Plate Decay", 50.0f);
    add (new APF (PID { pid::preDelay, kVersion }, "Plate Pre-delay", NR (0.0f, 100.0f, 0.1f), 15.0f, unit ("ms", 0)));
    percent (pid::duck, "Plate Duck", 30.0f);

    add (new APF (PID { pid::output, kVersion }, "Output", NR (-24.0f, 12.0f, 0.1f), 0.0f, unit ("dB", 1)));

    return { p.begin(), p.end() };
}

namespace
{
struct Help { const char* id; const char* title; const char* body; };
const Help kHelp[] = {
    { pid::retune,   "Retune Speed", "How fast a note is pulled to the nearest scale note. 0 ms is the hard, robotic effect. 20 to 60 ms is invisible correction for most singing. Over 150 ms keeps natural slides and only fixes long, flat notes." },
    { pid::tuneAmount, "Tune Amount", "How far to move toward the scale note. 100% is the full correction, 50% leaves the note halfway between sung and perfect." },
    { pid::flex,     "Flex-Tune", "Leaves notes alone when they are already within this many cents of a scale note, so expressive vibrato and slides survive. Raise it for a more natural result." },
    { pid::tuneOn,   "Tune", "Turns pitch correction on or off. Harmonies and formant still work when it is off." },
    { pid::tuneMode, "Tune Mode", "Scale snaps to the key and scale you pick. MIDI follows the notes sent to the plug-in instead, and held chords also drive the harmonies." },
    { pid::key,      "Key", "The home note of the song. Pitch correction and harmonies stay inside this key." },
    { pid::scale,    "Scale", "Which notes count as in tune. Major and Minor fit most songs; Chromatic snaps to every semitone." },
    { pid::formant,  "Formant", "Moves the vocal tract resonances without changing the sung note. Down sounds bigger and darker, up sounds smaller and brighter." },
    { pid::range,    "Voice Range", "Where your voice sits. Low is for bass and baritone, High for sopranos. Wide covers everything but is a little slower to lock on." },
    { pid::sensitivity, "Sensitivity", "How readily breathy or soft sounds count as pitched. Raise it if quiet notes aren't being tuned, lower it if noise is being tuned." },
    { pid::midiLatch, "MIDI Latch", "In MIDI mode, keeps the last note after you release the key so the voice holds that pitch." },
    { pid::harm1,    "Harmony 1", "How many scale steps above (or below) the sung note the first harmony sings. +2 is a third, +4 a fifth, -3 a fourth below." },
    { pid::harm1Level, "Harmony 1 Level", "How loud the first harmony voice is. 0% turns it off." },
    { pid::harm2,    "Harmony 2", "How many scale steps above (or below) the sung note the second harmony sings." },
    { pid::harm2Level, "Harmony 2 Level", "How loud the second harmony voice is. 0% turns it off." },
    { pid::humanize, "Humanize", "Adds small natural drift in pitch and timing to the harmonies so they sound like another singer, not a copy." },
    { pid::width,    "Harmony Width", "Spreads the harmony voices across the stereo field." },
    { pid::dbl,      "Double", "Adds two softly detuned, slightly late copies of your voice, panned apart: the classic double-tracked vocal." },
    { pid::dblSpread, "Double Spread", "How far apart the two doubles are panned." },
    { pid::dblDrift, "Double Drift", "How much the doubles wander in pitch and timing. More drift sounds more like a separate take." },
    { pid::input,    "Input", "Trim before everything else. Aim for the compressor's gain reduction meter to move on the loud words." },
    { pid::lowCut,   "Low Cut", "Removes rumble, plosives and proximity boom below this frequency. 80 to 120 Hz suits most voices." },
    { pid::comp,     "Compress", "Opto-style leveling. More turns the threshold down so quiet parts come up and loud parts are held. It releases slowly after big peaks, like a classic opto compressor." },
    { pid::compGain, "Compress Gain", "Make-up gain after the compressor." },
    { pid::limitMode, "Limit Mode", "Switches the compressor from gentle compression to a faster, higher-ratio limiting action." },
    { pid::deess,    "De-ess", "Turns down harsh S and T sounds only when they stick out, leaving the rest of the voice untouched." },
    { pid::essFreq,  "De-ess Frequency", "Where the sibilance lives. Women's voices are usually 7 to 9 kHz, men's 5 to 7 kHz." },
    { pid::warmth,   "Warmth", "Tape-style saturation. Adds gentle harmonics and a little low-end weight for a closer, more intimate sound." },
    { pid::mud,      "Mud Cut", "Dips the 300 Hz area where recordings get boxy and cloudy." },
    { pid::presence, "Presence", "Lifts the 3 to 4 kHz area so the voice sits forward and the words are clear." },
    { pid::air,      "Air", "A soft high shelf above 10 kHz for breath and sparkle." },
    { pid::delayMix, "Delay", "Amount of tempo-synced ping-pong echo." },
    { pid::delayTime, "Delay Time", "Echo length as a note value of the song's tempo." },
    { pid::delayFb,  "Delay Feedback", "How many repeats the echo makes." },
    { pid::plate,    "Plate", "Amount of plate reverb, the smooth, dense room used on countless vocals." },
    { pid::decay,    "Plate Decay", "How long the reverb tail rings." },
    { pid::preDelay, "Plate Pre-delay", "Gap before the reverb starts. A little keeps the words clear in front of the tail." },
    { pid::duck,     "Plate Duck", "Pushes the reverb down while you sing and lets it bloom in the gaps." },
    { pid::mix,      "Mix", "Blend of the processed voice with your original (delay-matched) recording." },
    { pid::output,   "Output", "Final level of the plug-in." },
};
} // namespace

juce::String getHelpText (const juce::String& id)
{
    for (auto& h : kHelp) if (id == h.id) return h.body;
    return {};
}
juce::String getHelpTitle (const juce::String& id)
{
    for (auto& h : kHelp) if (id == h.id) return h.title;
    return {};
}
} // namespace vs
