#include "Params.h"

namespace mist
{
using juce::String;
using juce::StringArray;

static StringArray divNames()
{
    StringArray s;
    for (int i = 0; i < numSyncDivs; ++i) s.add (syncDivNames[i]);
    return s;
}

String formatValue (Unit u, float v)
{
    auto sgn = [] (float x, int dp) { return (x > 0.0f ? "+" : "") + String (x, dp); };
    switch (u)
    {
        case Unit::Pct:       return String (juce::roundToInt (v * 100.0f)) + " %";
        case Unit::PctWide:   return String (juce::roundToInt (v * 100.0f)) + " %";
        case Unit::SignedPct: { const int p = juce::roundToInt (v * 100.0f); return (p > 0 ? "+" : "") + String (p) + " %"; }
        case Unit::Ms:        return v < 100.0f ? String (v, 1) + " ms" : String (juce::roundToInt (v)) + " ms";
        case Unit::Sec:       return v < 10.0f ? String (v, 2) + " s" : String (v, 1) + " s";
        case Unit::Hz:        return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (juce::roundToInt (v)) + " Hz";
        case Unit::Db:        return sgn (v, 1) + " dB";
        case Unit::St:        return String (std::abs (v - std::round (v)) < 0.005f ? String (juce::roundToInt (v)) : String (v, 2)) + " st";
        case Unit::SignedSt:  { const bool whole = std::abs (v - std::round (v)) < 0.005f;
                                const String t = whole ? String (juce::roundToInt (v)) : String (v, 2);
                                return (v > 0.004f ? "+" : "") + t + " st"; }
        case Unit::Cents:     return String (juce::roundToInt (v)) + " ct";
        case Unit::PerSec:    return v < 10.0f ? String (v, 1) + " /s" : String (juce::roundToInt (v)) + " /s";
        case Unit::Mult:      return (v > 0.004f ? "+" : "") + String (v, 2) + "x";
        case Unit::Note:      return juce::MidiMessage::getMidiNoteName (juce::roundToInt (v), true, true, 3);
        case Unit::Count:     return String (juce::roundToInt (v));
        case Unit::None:      break;
    }
    return String (v, 2);
}

static int parseNoteName (const String& t)
{
    // "C#2", "Eb3", "a 4" ...
    auto s = t.trim().toLowerCase();
    if (s.isEmpty()) return -1;
    static const int base[7] = { 9, 11, 0, 2, 4, 5, 7 };   // a b c d e f g
    const juce::juce_wchar c = s[0];
    if (c < 'a' || c > 'g') return -1;
    int note = base[c - 'a'];
    int idx = 1;
    while (idx < s.length() && (s[idx] == '#' || s[idx] == 'b' || s[idx] == ' '))
    {
        if (s[idx] == '#') ++note; else if (s[idx] == 'b') --note;
        ++idx;
    }
    const int oct = s.substring (idx).getIntValue();
    return (oct + 2) * 12 + note;   // octave 3 = middle C (60)
}

float parseValue (Unit u, const String& text, float fallback)
{
    if (u == Unit::Note)
    {
        const int n = parseNoteName (text);
        if (n >= 0) return (float) n;
        return text.containsAnyOf ("0123456789") ? text.getFloatValue() : fallback;
    }
    const String num = text.retainCharacters ("-+.0123456789");
    if (num.isEmpty()) return fallback;
    float v = num.getFloatValue();
    const auto lower = text.toLowerCase();
    if (u == Unit::Pct || u == Unit::PctWide || u == Unit::SignedPct) return v / 100.0f;
    if (u == Unit::Hz)  return lower.contains ("k") ? v * 1000.0f : v;
    if (u == Unit::Sec) return lower.contains ("ms") ? v / 1000.0f : v;
    return v;
}

const std::vector<int>& chordIntervals (int c)
{
    static const std::vector<std::vector<int>> t {
        { 0 }, { 0, 12 }, { 0, 7 }, { 0, 4, 7 }, { 0, 3, 7 }, { 0, 5, 7 }, { 0, 4, 7, 11 }, { 0, 3, 7, 10 } };
    return t[(size_t) juce::jlimit (0, (int) t.size() - 1, c)];
}

//==============================================================================
const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> defs = []
    {
        using namespace ids;
        std::vector<ParamDef> d;
        auto F = [&] (const char* id, const char* name, Unit u, float lo, float hi, float centre, float step, float def,
                      float MistParams::* f, bool morphable = true)
        {
            ParamDef p; p.kind = Kind::Float; p.id = id; p.name = name; p.unit = u; p.lo = lo; p.hi = hi; p.centre = centre;
            p.step = step; p.def = def; p.f = f; p.morphable = morphable; d.push_back (std::move (p));
        };
        auto C = [&] (const char* id, const char* name, StringArray ch, int def, int MistParams::* i)
        {
            ParamDef p; p.kind = Kind::Choice; p.id = id; p.name = name; p.choices = std::move (ch);
            p.lo = 0; p.hi = (float) p.choices.size() - 1; p.def = (float) def; p.i = i; d.push_back (std::move (p));
        };
        auto B = [&] (const char* id, const char* name, bool def, bool MistParams::* b)
        {
            ParamDef p; p.kind = Kind::Bool; p.id = id; p.name = name; p.def = def ? 1.0f : 0.0f; p.b = b; d.push_back (std::move (p));
        };
        auto I = [&] (const char* id, const char* name, Unit u, int lo, int hi, int def, int MistParams::* i)
        {
            ParamDef p; p.kind = Kind::Int; p.id = id; p.name = name; p.unit = u; p.lo = (float) lo; p.hi = (float) hi;
            p.def = (float) def; p.i = i; d.push_back (std::move (p));
        };

        // ---- first eight: Live Configure / Push bank 1 ----
        C (mode, "Mode", modeNames, 0, &MistParams::mode);
        F (mix, "Mix", Unit::Pct, 0, 1, 0, 0, 0.5f, &MistParams::mix, false);
        B (freeze, "Freeze", false, &MistParams::freeze);
        F (macroX, "Macro X", Unit::Pct, 0, 1, 0, 0, 0.5f, nullptr, false);
        F (macroY, "Macro Y", Unit::Pct, 0, 1, 0, 0, 0.5f, nullptr, false);
        F (grainSize, "Grain Size", Unit::Ms, 5, 500, 100, 0, 120, &MistParams::grainSizeMs);
        F (density, "Density", Unit::PerSec, 0.5f, 200, 20, 0, 20, &MistParams::density);
        F (pitch, "Pitch", Unit::SignedSt, -24, 24, 0, 0.01f, 0, &MistParams::pitch);
        B (morphOn, "Morph On", false, nullptr);

        // ---- output strip ----
        F (inputDb, "Input", Unit::Db, -24, 24, 0, 0, 0, &MistParams::inputDb, false);
        F (outputDb, "Output", Unit::Db, -24, 24, 0, 0, 0, &MistParams::outputDb, false);
        F (width, "Width", Unit::PctWide, 0, 2, 0, 0, 1, &MistParams::width);
        F (lowCut, "Low Cut", Unit::Hz, 20, 2000, 200, 0, 20, &MistParams::lowCutHz);
        F (highCut, "High Cut", Unit::Hz, 500, 20000, 6000, 0, 20000, &MistParams::highCutHz);
        F (reverb, "Reverb", Unit::Pct, 0, 1, 0, 0, 0.25f, &MistParams::reverb);
        F (reverbSize, "Reverb Size", Unit::Pct, 0, 1, 0, 0, 0.6f, &MistParams::reverbSize);
        F (reverbDecay, "Reverb Decay", Unit::Sec, 0.3f, 20, 3, 0, 3, &MistParams::reverbDecay);
        F (duck, "Duck", Unit::Pct, 0, 1, 0, 0, 0, &MistParams::duck);

        // ---- cloud ----
        C (source, "Source", { "Live", "Sample" }, 0, &MistParams::source);
        B (densitySync, "Density Sync", false, &MistParams::densitySync);
        C (densityDiv, "Density Division", divNames(), 4, &MistParams::densityDiv);
        F (position, "Position", Unit::Pct, 0, 1, 0, 0, 0.2f, &MistParams::position);
        F (spray, "Spray", Unit::Pct, 0, 1, 0, 0, 0.15f, &MistParams::spray);
        F (pitchScatter, "Pitch Scatter", Unit::St, 0, 24, 0, 0, 0, &MistParams::pitchScatter);
        C (pitchQuant, "Pitch Quantize", { "Off", "Semitone", "Octave", "Oct+5th", "Major", "Minor", "Pentatonic" }, 0, &MistParams::pitchQuant);
        F (reverseProb, "Reverse", Unit::Pct, 0, 1, 0, 0, 0, &MistParams::reverseProb);
        C (window, "Window", { "Hann", "Gauss", "Triangle", "Trapezoid", "Perc", "Reverse Perc" }, 0, &MistParams::window);
        F (spread, "Spread", Unit::Pct, 0, 1, 0, 0, 0.5f, &MistParams::stereoSpread);
        F (scan, "Scan", Unit::Mult, -2, 2, 0, 0, 0, &MistParams::scan);
        F (feedback, "Feedback", Unit::Pct, 0, 0.95f, 0, 0, 0, &MistParams::feedback);
        F (jitter, "Jitter", Unit::Pct, 0, 1, 0, 0, 0.3f, &MistParams::timingJitter);
        C (grainFilter, "Grain Filter", { "Off", "Low-pass", "Band-pass", "High-pass" }, 0, &MistParams::grainFilter);
        F (grainCutoff, "Grain Cutoff", Unit::Hz, 40, 18000, 1500, 0, 2000, &MistParams::grainCutoffHz);
        F (grainFilterRand, "Cutoff Random", Unit::Pct, 0, 1, 0, 0, 0, &MistParams::grainFilterRand);
        F (grainRes, "Grain Resonance", Unit::Pct, 0, 1, 0, 0, 0.3f, &MistParams::grainResonance);
        F (grainDrive, "Grain Drive", Unit::Pct, 0, 1, 0, 0, 0, &MistParams::grainDrive);
        F (grainDetune, "Grain Detune", Unit::Cents, 0, 100, 0, 0, 0, &MistParams::grainDetuneCents);

        // ---- echo ----
        F (echoTime, "Echo Time", Unit::Ms, 10, 2000, 400, 0, 400, &MistParams::echoTimeMs);
        B (echoSync, "Echo Sync", false, &MistParams::echoSync);
        C (echoDiv, "Echo Division", divNames(), 6, &MistParams::echoDiv);
        F (splice, "Splice", Unit::Ms, 10, 500, 120, 0, 150, &MistParams::spliceMs);
        F (echoPitch, "Echo Pitch", Unit::SignedSt, -24, 24, 0, 0.01f, 12, &MistParams::echoPitch);
        B (echoReverse, "Echo Reverse", true, &MistParams::echoReverse);
        F (recycle, "Recycle", Unit::Pct, 0, 1, 0, 0, 0.4f, &MistParams::recycle);
        F (echoTone, "Echo Tone", Unit::Pct, 0, 1, 0, 0, 0.5f, &MistParams::echoTone);
        F (echoSpread, "Echo Spread", Unit::Pct, 0, 1, 0, 0, 0.5f, &MistParams::echoSpread);
        F (echoJitter, "Echo Jitter", Unit::Pct, 0, 1, 0, 0, 0, &MistParams::echoJitter);
        F (echoDrift, "Echo Drift", Unit::Pct, 0, 1, 0, 0, 0, &MistParams::echoDrift);
        F (echoPitch2, "Harmony Pitch", Unit::SignedSt, -24, 24, 0, 0.01f, 0, &MistParams::echoPitch2);
        F (echoPitch2Mix, "Harmony Mix", Unit::Pct, 0, 1, 0, 0, 0, &MistParams::echoPitch2Mix);

        // ---- spectral ----
        F (blur, "Blur", Unit::Pct, 0, 1, 0, 0, 0.3f, &MistParams::blur);
        F (specShift, "Shift", Unit::SignedSt, -24, 24, 0, 0.01f, 0, &MistParams::specShift);
        F (resonance, "Resonance", Unit::Pct, 0, 1, 0, 0, 0, &MistParams::resonance);
        I (resRoot, "Resonator Root", Unit::Note, 24, 96, 48, &MistParams::resRoot);
        C (resChord, "Resonator Chord", { "Single", "Octave", "Fifth", "Major", "Minor", "Sus4", "Maj7", "Min7" }, 0, &MistParams::resChord);
        F (resSharpness, "Sharpness", Unit::Pct, 0, 1, 0, 0, 0.5f, &MistParams::resSharpness);
        F (tilt, "Tilt", Unit::SignedPct, -1, 1, 0, 0, 0, &MistParams::tilt);
        F (freezeFade, "Freeze Fade", Unit::Ms, 10, 4000, 300, 0, 300, &MistParams::freezeFadeMs);
        F (drift, "Drift", Unit::Pct, 0, 1, 0, 0, 0.2f, &MistParams::drift);
        F (specGate, "Gate", Unit::Pct, 0, 1, 0, 0, 0, &MistParams::specGate);

        // ---- 1.1: appended so 1.0 sessions, automation and Live mappings keep their slots ----
        C (binFx, "Bin FX", { "Off", "Scramble", "Spectral Delay", "Comb", "Robot", "Whisper", "Crush" }, 0, &MistParams::binFx);
        F (binMix, "Bin Mix", Unit::Pct, 0, 1, 0, 0, 0.5f, &MistParams::binMix);
        F (binChar, "Bin Character", Unit::Pct, 0, 1, 0, 0, 0.5f, &MistParams::binChar);
        F (binMotion, "Bin Motion", Unit::Pct, 0, 1, 0, 0, 0.3f, &MistParams::binMotion);
        F (binFeedback, "Bin Feedback", Unit::Pct, 0, 0.9f, 0, 0, 0.3f, &MistParams::binFeedback);

        B (spCapture, "Spectral Capture", false, &MistParams::spCapture);
        C (spSource, "Spectral Source", { "Live", "File" }, 0, &MistParams::spSource);
        B (spPlay, "Spectral Play", false, &MistParams::spPlay);
        F (spSpeed, "Spectral Speed", Unit::Mult, -2, 2, 0, 0, 1, &MistParams::spSpeed);
        F (spStart, "Spectral Start", Unit::Pct, 0, 1, 0, 0, 0, &MistParams::spStart);
        F (spLength, "Spectral Length", Unit::Pct, 0, 1, 0, 0, 1, &MistParams::spLength);
        F (spScatter, "Spectral Scatter", Unit::Pct, 0, 1, 0, 0, 0, &MistParams::spScatter);
        F (spCross, "Spectral Cross", Unit::Pct, 0, 1, 0, 0, 0, &MistParams::spCross);

        B (fragOn, "Fragment Seq", false, &MistParams::fragOn);
        I (fragSteps, "Fragment Steps", Unit::Count, 2, 16, 8, &MistParams::fragSteps);
        C (fragDiv, "Fragment Rate", divNames(), 4, &MistParams::fragDiv);
        C (fragOrder, "Fragment Order", { "Forward", "Backward", "Ping-Pong", "Random", "Shuffle", "Drunk" }, 0, &MistParams::fragOrder);
        I (fragSlices, "Fragment Slices", Unit::Count, 2, 16, 8, &MistParams::fragSlices);
        F (fragRange, "Fragment Range", Unit::Pct, 0, 1, 0, 0, 0.5f, &MistParams::fragRange);
        C (fragPitch, "Fragment Pitch", { "Flat", "Octaves", "Fifths", "Arp Up", "Arp Down", "Random" }, 0, &MistParams::fragPitch);
        F (fragPitchDepth, "Fragment Pitch Depth", Unit::Pct, 0, 1, 0, 0, 1, &MistParams::fragPitchDepth);
        F (fragProb, "Fragment Probability", Unit::Pct, 0, 1, 0, 0, 1, &MistParams::fragProb);
        F (fragGate, "Fragment Gate", Unit::Pct, 0.05f, 1, 0, 0, 0.8f, &MistParams::fragGate);
        F (fragSwing, "Fragment Swing", Unit::Pct, 0, 1, 0, 0, 0, &MistParams::fragSwing);
        jassert ((int) d.size() <= kMaxDefs);
        return d;
    }();
    return defs;
}

int defIndex (const String& id)
{
    const auto& d = paramDefs();
    for (size_t k = 0; k < d.size(); ++k)
        if (id == d[k].id) return (int) k;
    return -1;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    for (const auto& d : paramDefs())
    {
        const juce::ParameterID pid { d.id, 1 };
        switch (d.kind)
        {
            case Kind::Float:
            {
                juce::NormalisableRange<float> r (d.lo, d.hi, d.step);
                if (d.centre > d.lo && d.centre < d.hi) r.setSkewForCentre (d.centre);
                const Unit u = d.unit;
                const float lo = d.lo, hi = d.hi;
                auto attr = juce::AudioParameterFloatAttributes()
                                .withStringFromValueFunction ([u] (float v, int) { return formatValue (u, v); })
                                .withValueFromStringFunction ([u, lo, hi] (const String& t) { return juce::jlimit (lo, hi, parseValue (u, t, lo)); });
                l.add (std::make_unique<juce::AudioParameterFloat> (pid, d.name, r, d.def, attr));
                break;
            }
            case Kind::Choice:
                l.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, d.choices, (int) d.def));
                break;
            case Kind::Bool:
                l.add (std::make_unique<juce::AudioParameterBool> (pid, d.name, d.def > 0.5f));
                break;
            case Kind::Int:
            {
                const Unit u = d.unit;
                const int lo = (int) d.lo, hi = (int) d.hi;
                auto attr = juce::AudioParameterIntAttributes()
                                .withStringFromValueFunction ([u] (int v, int) { return formatValue (u, (float) v); })
                                .withValueFromStringFunction ([u, lo, hi] (const String& t) { return juce::jlimit (lo, hi, juce::roundToInt (parseValue (u, t, (float) lo))); });
                l.add (std::make_unique<juce::AudioParameterInt> (pid, d.name, lo, hi, (int) d.def, attr));
                break;
            }
        }
    }
    return l;
}

String getParamHelp (const String& id)
{
    struct H { const char* id; const char* text; };
    static const H table[] = {
        { ids::mode,       "Cloud: granular clouds from live input or a sample. Echo: reverse and pitch-shifted granular echo. Spectral: freeze, blur, shift and resonate the spectrum." },
        { ids::mix,        "Balance between your dry signal and the processed sound. Use 100% on a send or return track." },
        { ids::freeze,     "Cloud: stops recording so the clouds keep playing the same captured audio. Echo: holds the loop. Spectral: freezes the current spectrum into a sustained pad." },
        { ids::macroX,     "Horizontal position on the morph pad. With Morph On it blends the left corners (A, C) into the right corners (B, D)." },
        { ids::macroY,     "Vertical position on the morph pad. With Morph On it blends the bottom corners (C, D) into the top corners (A, B). Automate or map it to a macro for one-knob sweeps." },
        { ids::grainSize,  "Length of each grain. Short grains sound granular and glitchy; long grains blur into smooth textures." },
        { ids::density,    "How many grains start every second. Low values give sparse, rhythmic grains; high values make a continuous cloud." },
        { ids::pitch,      "Pitch shift of every grain in semitones. +12 is an octave up, -12 an octave down." },
        { ids::morphOn,    "When on, the XY pad blends the four stored corner snapshots and the knobs show the morphed values with a thin orange arc. Choices and switches always follow the controls." },
        { ids::inputDb,    "Gain applied to the input before it reaches the processor." },
        { ids::outputDb,   "Final output level." },
        { ids::width,      "Stereo width of the processed sound. 0% is mono, 100% is normal, 200% is extra wide." },
        { ids::lowCut,     "Removes low frequencies from the processed sound only, keeping the mix clean." },
        { ids::highCut,    "Removes high frequencies from the processed sound only." },
        { ids::reverb,     "Amount of reverb tail added to the processed sound. Great for smoothing out grains." },
        { ids::reverbSize, "Size of the reverb space. Larger sounds wider and slower." },
        { ids::reverbDecay,"How long the reverb tail rings, in seconds." },
        { ids::duck,       "Lowers the processed sound while your input is loud, then lets it swell back in the gaps." },
        { ids::source,     "Live: grains are cut from the incoming audio. Sample: grains are cut from a loaded audio file." },
        { ids::densitySync,"Locks the grain rate to the host tempo, so grains pulse in time." },
        { ids::densityDiv, "Grain rate as a note value when Sync is on." },
        { ids::position,   "Where grains are picked from. Live: how far back in the last 4 seconds (0% is now). Sample: the position inside the file." },
        { ids::spray,      "Random scatter of the grain position around Position. Higher values smear the source over a wider area." },
        { ids::pitchScatter,"Random pitch offset per grain, in semitones. Adds shimmer and choir-like spread." },
        { ids::pitchQuant, "Snaps each grain's pitch to a musical set of notes (octaves, fifths, major, minor, pentatonic) so scattered pitches stay in tune." },
        { ids::reverseProb,"Chance that a grain plays backwards. 100% reverses every grain." },
        { ids::window,     "Shape of each grain's volume envelope. Hann and Gauss are smooth; Perc is a sharp attack with a decay; Reverse Perc swells into each grain." },
        { ids::spread,     "Random stereo position per grain. 0% is centred, 100% scatters grains across the stereo field." },
        { ids::scan,       "Sample mode: moves the playhead through the file. 1x is real time, negative runs backwards, 0 holds a single spot." },
        { ids::feedback,   "Feeds the output of the clouds back into the capture buffer, building dense layered textures. Keep it moderate." },
        { ids::jitter,     "Randomness of grain start times. 0% is perfectly regular and rhythmic, 100% is fully random." },
        { ids::grainFilter,"Per-grain filter type. Each grain gets its own filter, so a random cutoff colours every grain differently." },
        { ids::grainCutoff,"Centre or cutoff frequency of the per-grain filter." },
        { ids::grainFilterRand,"Random cutoff per grain, up to three octaves either way, for sparkly, varied textures." },
        { ids::grainRes,   "Resonance of the per-grain filter. Higher values ring and whistle." },
        { ids::grainDrive, "Saturates each grain individually for grit and warmth." },
        { ids::grainDetune,"Random fine detune per grain, up to 100 cents. Gives a chorused, ensemble feel." },
        { ids::echoTime,   "Delay time between echoes in milliseconds (when Sync is off)." },
        { ids::echoSync,   "Locks the echo time to the host tempo." },
        { ids::echoDiv,    "Echo time as a note value when Sync is on." },
        { ids::splice,     "Length of the small slices (splices) the echo is made from. Short splices are glitchy, long ones are smooth." },
        { ids::echoPitch,  "Pitch shift of the echoes in semitones. Each recycle pass shifts again, so +12 climbs in octaves." },
        { ids::echoReverse,"Plays every splice backwards for crystalline reverse echoes." },
        { ids::recycle,    "How much of the echo is fed back into itself. Higher values give long trails." },
        { ids::echoTone,   "Tone of the feedback path, from dark (0%) to bright (100%)." },
        { ids::echoSpread, "Ping-pong amount. Moves successive echoes between the left and right sides." },
        { ids::echoJitter, "Random variation of splice length and start offset for loose, organic echoes." },
        { ids::echoDrift,  "Random pitch drift per splice, up to 50 cents, for a drifting tape-like detune." },
        { ids::echoPitch2, "Pitch of the second (harmony) splicer voice, in semitones." },
        { ids::echoPitch2Mix,"Level of the harmony voice. Try +7 or +12 for instant chords." },
        { ids::blur,       "Smears the spectrum over time, up to about 4 seconds, turning sounds into soft washes." },
        { ids::specShift,  "Shifts all frequencies up or down in semitones. Moves the whole spectrum, so harmonic sounds can become bell-like." },
        { ids::resonance,  "Amount of tuned resonator. It rings the notes of the chosen chord out of whatever goes in." },
        { ids::resRoot,    "Root note of the resonator chord. Type a note name such as C2 or F#1." },
        { ids::resChord,   "Chord that the resonator rings: single note, octave, fifth, major, minor, sus4, major 7th or minor 7th." },
        { ids::resSharpness,"Width of the resonant peaks. Higher values are narrow and pitched, lower values are broad and airy." },
        { ids::tilt,       "Tilts the spectrum. Negative is darker, positive is brighter." },
        { ids::freezeFade, "How long the crossfade into and out of the frozen spectrum takes." },
        { ids::drift,      "Adds gentle movement to the frozen spectrum so a freeze does not sound static." },
        { ids::specGate,   "Removes quiet frequency bins. Higher values leave only the strongest partials." },
        { ids::binFx,      "Per-bin spectral effect. Scramble shuffles bins, Spectral Delay delays each frequency by a different time, Comb carves moving teeth, Robot flattens phases, Whisper randomises them, Crush quantises levels." },
        { ids::binMix,     "Depth of the bin effect. 0% is off, 100% is the full effect." },
        { ids::binChar,    "Scramble: how far bins move. Delay: delay time (up to 1.5 s). Comb: spacing of the teeth. Robot / Whisper: smooths the spectrum. Crush: size of the level steps." },
        { ids::binMotion,  "Scramble: how often bins are reshuffled. Delay: low bins short, high bins long. Comb: sweep speed. Crush: holds levels across neighbouring bins." },
        { ids::binFeedback,"Spectral Delay only: how much of each delayed bin is fed back, for long smeared trails." },
        { ids::spCapture,  "Live source: switch on to record the incoming spectrum into the spectral sampler (up to about 12 seconds), switch off to stop." },
        { ids::spSource,   "Live records the input with the Capture switch. File analyses the loaded sample (load one on the Cloud page or drop it on the display)." },
        { ids::spPlay,     "Plays the spectral sample instead of the input. Speed stretches time without changing pitch; Shift, Blur, Freeze, Bin FX and the Resonator still apply." },
        { ids::spSpeed,    "Playback speed of the spectral sample. 1x is real time, 0 holds one moment, negative plays backwards. Pitch stays the same." },
        { ids::spStart,    "Start of the spectral sample loop." },
        { ids::spLength,   "Length of the spectral sample loop, as part of what follows the start." },
        { ids::spScatter,  "Reads every frequency bin from a random nearby moment, smearing the sample into a shimmering texture." },
        { ids::spCross,    "Imposes the live input's tone (spectral envelope) on the spectral sample, like a vocoder. Silence in, silence out at 100%." },
        { ids::fragOn,     "Fragment sequencer: cuts the grain source into slices and plays one slice per step, in time with the host tempo." },
        { ids::fragSteps,  "Number of steps in the fragment pattern." },
        { ids::fragDiv,    "Length of each step as a note value." },
        { ids::fragOrder,  "Order the slices are played in: forward, backward, ping-pong, random, a new shuffle each cycle, or a drunk walk to neighbouring slices." },
        { ids::fragSlices, "Number of slices the source region is cut into." },
        { ids::fragRange,  "How much of the source the slices cover, from Position. Live: up to 4 seconds back. Sample: up to the whole file." },
        { ids::fragPitch,  "Pitch pattern added per step: flat, octaves, fifths, arpeggio up or down, or a fixed random melody." },
        { ids::fragPitchDepth,"Scales the step pitch pattern. 50% halves every interval." },
        { ids::fragProb,   "Chance that each step plays. Lower values leave random gaps in the pattern." },
        { ids::fragGate,   "Part of each step in which grains are spawned. Short gates give choppy, staccato steps." },
        { ids::fragSwing,  "Delays every second step for a shuffled groove. 100% moves it half a step later." },
    };
    for (const auto& h : table)
        if (id == h.id) return h.text;
    return {};
}
} // namespace mist
