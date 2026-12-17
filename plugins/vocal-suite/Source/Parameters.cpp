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

    // ---- Wave 2 (appended after Output so the older parameter order, and Push's first 8, never change) ----
    add (new APB (PID { pid::riderOn, kVersion }, "Rider On", false));
    add (new APF (PID { pid::riderTarget, kVersion }, "Rider Target", NR (-30.0f, -10.0f, 0.1f), -20.0f, unit ("dB", 1)));
    add (new APF (PID { pid::riderRange, kVersion }, "Rider Range", NR (0.0f, 15.0f, 0.1f), 6.0f, unit ("dB", 1)));
    percent (pid::riderSpeed, "Rider Speed", 50.0f);
    add (new APF (PID { pid::riderGate, kVersion }, "Rider Gate", NR (-70.0f, -30.0f, 0.1f), -52.0f, unit ("dB", 0)));

    add (new APC (PID { pid::harmSource, kVersion }, "Harmony Source", harmSourceNames(), 0));
    add (new APC (PID { pid::harmVoicing, kVersion }, "Chord Voicing", harmVoicingNames(), 0));
    percent (pid::harm3Level, "Harmony 3 Level", 0.0f);
    percent (pid::harm4Level, "Harmony 4 Level", 0.0f);

    percent (pid::adlib, "Ad-lib", 0.0f);
    add (new APC (PID { pid::adlibStyle, kVersion }, "Ad-lib Style", adlibStyleNames(), 0));
    percent (pid::adlibTone, "Ad-lib Tone", 50.0f);
    percent (pid::adlibGrit, "Ad-lib Grit", 30.0f);
    add (new APC (PID { pid::adlibThrow, kVersion }, "Ad-lib Throw", delayNames(), 1));
    add (new APF (PID { pid::adlibFb, kVersion }, "Ad-lib Feedback", NR (0.0f, 92.0f, 0.1f), 40.0f, pct()));
    percent (pid::adlibWidth, "Ad-lib Width", 80.0f);
    percent (pid::adlibDuck, "Ad-lib Duck", 60.0f);

    percent (pid::sheen, "Sheen", 0.0f);
    add (new APF (PID { pid::sheenFreq, kVersion }, "Sheen Frequency", skewed (2000.0f, 12000.0f, 5500.0f, 10.0f), 6000.0f, hz()));
    percent (pid::sheenShimmer, "Sheen Shimmer", 30.0f);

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
    { pid::midiLatch, "MIDI Latch", "Keeps the last note (MIDI tune mode) and the last chord (MIDI Chord harmony) after you release the keys, so the voice or harmonies keep singing it." },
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
    { pid::riderOn,  "Vocal Rider", "Turns on level riding ahead of the compressor, like an engineer moving the fader through the take. Quiet words come up and loud words come down toward the Target, so the compressor works less and the lyrics stay clear." },
    { pid::riderTarget, "Rider Target", "The level the rider aims for, measured over about a tenth of a second. Around -20 dB suits most vocals; raise it to ride the voice louder into the compressor." },
    { pid::riderRange, "Rider Range", "The most the rider may lift or lower the voice, in dB. 3 to 6 dB is invisible; more flattens the dynamics before the compressor even starts." },
    { pid::riderSpeed, "Rider Speed", "How quickly the rider follows the level. Slow moves like a hand on a fader across phrases; fast catches single loud syllables." },
    { pid::riderGate, "Rider Gate", "Below this level the rider freezes instead of pulling up breaths and room noise, then eases back to zero. Raise it if the rider lifts noise between phrases." },
    { pid::harmSource, "Harmony Source", "Scale makes harmonies at fixed scale steps (Harm 1 to 2). MIDI Chord makes them sing the notes of the chord you play to the plug-in on a MIDI track, so harmonies follow your chord changes exactly." },
    { pid::harmVoicing, "Chord Voicing", "Where the MIDI chord voices sit around the sung note. Above stacks them over the lead, Below stacks them under, Spread alternates above and below, Closest uses the nearest chord tones whichever way they lie." },
    { pid::harm3Level, "Harmony 3 Level", "Level of the third MIDI-chord voice. Only used when Harmony Source is MIDI Chord. 0% turns it off." },
    { pid::harm4Level, "Harmony 4 Level", "Level of the fourth MIDI-chord voice. Only used when Harmony Source is MIDI Chord. 0% turns it off." },
    { pid::adlib,    "Ad-lib", "Level of the ad-lib chain: a filtered, gritty, widened copy of your voice with tempo-synced echo throws, mixed in alongside the lead. Great for ad-libs and hype words." },
    { pid::adlibStyle, "Ad-lib Style", "Phone is a narrow band-pass, Radio a wider one, Bright keeps only the top end, Dark rolls the top off for a muffled, distant ad-lib." },
    { pid::adlibTone, "Ad-lib Tone", "Moves the filter of the chosen style from low to high in frequency." },
    { pid::adlibGrit, "Ad-lib Grit", "Saturation on the ad-lib bus. More grit makes the ad-lib sound pushed and edgy." },
    { pid::adlibThrow, "Ad-lib Throw", "Echo length of the ad-lib bus as a note value of the song's tempo." },
    { pid::adlibFb,  "Ad-lib Feedback", "How many repeats the ad-lib echoes make." },
    { pid::adlibWidth, "Ad-lib Width", "Spreads the ad-lib wide, with the echoes ping-ponging left and right." },
    { pid::adlibDuck, "Ad-lib Duck", "Pushes the ad-lib bus down while the lead is singing so ad-libs and throws bloom in the gaps." },
    { pid::sheen,    "Sheen", "Adds expensive-sounding top end: the highs are excited with fresh harmonics and a slowly moving, widened shimmer. Gentler and more musical than a plain EQ boost." },
    { pid::sheenFreq, "Sheen Frequency", "Where the sheen starts. Lower values add body to the upper mids, higher values only add sparkle." },
    { pid::sheenShimmer, "Sheen Shimmer", "How much the sheen wobbles and spreads across the stereo field." },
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
