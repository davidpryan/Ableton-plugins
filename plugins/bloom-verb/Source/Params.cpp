#include "Params.h"

namespace bloom
{
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;
using APInt = juce::AudioParameterInt;
using juce::ParameterID;
using juce::NormalisableRange;
using juce::String;

static String pct (float v, int) { return String (juce::roundToInt (v * 100.0f)) + " %"; }
static String secs (float v, int) { return v < 10.0f ? String (v, 2) + " s" : String (v, 1) + " s"; }
static String msTxt (float v, int) { return v < 100.0f ? String (v, 1) + " ms" : String (juce::roundToInt (v)) + " ms"; }
static String hz (float v, int) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (juce::roundToInt (v)) + " Hz"; }
static String db (float v, int) { return String (v, 1) + " dB"; }
static String st (float v, int) { const int i = juce::roundToInt (v); return (i > 0 ? "+" : "") + String (i) + " st"; }
static String xmul (float v, int) { return String (v, 2) + "x"; }
static String signedPct (float v, int) { const int i = juce::roundToInt (v * 100.0f); return (i > 0 ? "+" : "") + String (i) + " %"; }

static NormalisableRange<float> skewed (float lo, float hi, float centre)
{
    NormalisableRange<float> r (lo, hi);
    r.setSkewForCentre (centre);
    return r;
}

juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout l;
    auto F = [&] (const char* id, const char* name, NormalisableRange<float> r, float def, String (*fn) (float, int))
    {
        l.add (std::make_unique<APF> (ParameterID { id, 1 }, name, r, def, juce::AudioParameterFloatAttributes().withStringFromValueFunction (fn)));
    };
    auto C = [&] (const char* id, const char* name, const juce::StringArray& choices, int def)
    { l.add (std::make_unique<APC> (ParameterID { id, 1 }, name, choices, def)); };
    auto B = [&] (const char* id, const char* name, bool def)
    { l.add (std::make_unique<APB> (ParameterID { id, 1 }, name, def)); };

    // core (first eight = Live Configure / Push bank 1)
    C (ids::mode, "Mode", modeNames, 0);
    F (ids::mix, "Mix", { 0.0f, 1.0f }, 0.35f, pct);
    F (ids::decay, "Decay", skewed (0.1f, 60.0f, 4.0f), 4.0f, secs);
    F (ids::size, "Size", { 0.0f, 1.0f }, 0.6f, pct);
    F (ids::predelay, "Pre-Delay", skewed (0.0f, 500.0f, 40.0f), 20.0f, msTxt);
    F (ids::shim1, "Shimmer", { 0.0f, 1.0f }, 0.45f, pct);
    F (ids::bloom, "Bloom", { 0.0f, 1.0f }, 0.0f, pct);
    B (ids::freeze, "Freeze", false);
    // tone / space
    F (ids::diffusion, "Diffusion", { 0.0f, 1.0f }, 0.75f, pct);
    F (ids::modDepth, "Mod Depth", { 0.0f, 1.0f }, 0.4f, pct);
    F (ids::modRate, "Mod Rate", { 0.0f, 1.0f }, 0.3f, pct);
    F (ids::hiDamp, "Hi Damp", skewed (1000.0f, 20000.0f, 6000.0f), 9000.0f, hz);
    F (ids::bassMult, "Bass Mult", skewed (0.25f, 2.0f, 1.0f), 1.0f, xmul);
    F (ids::lowCut, "Low Cut", skewed (20.0f, 2000.0f, 200.0f), 20.0f, hz);
    F (ids::highCut, "High Cut", skewed (1000.0f, 20000.0f, 6000.0f), 20000.0f, hz);
    F (ids::duck, "Duck", { 0.0f, 1.0f }, 0.0f, pct);
    F (ids::width, "Width", { 0.0f, 2.0f }, 1.0f, pct);
    F (ids::output, "Output", { -24.0f, 12.0f }, 0.0f, db);
    B (ids::kill, "Kill", false);
    // shimmer
    l.add (std::make_unique<APF> (ParameterID { ids::pitch1, 1 }, "Shimmer Pitch 1", NormalisableRange<float> (-12.0f, 24.0f, 1.0f), 12.0f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction (st)));
    l.add (std::make_unique<APF> (ParameterID { ids::pitch2, 1 }, "Shimmer Pitch 2", NormalisableRange<float> (-24.0f, 24.0f, 1.0f), 7.0f,
                                  juce::AudioParameterFloatAttributes().withStringFromValueFunction (st)));
    F (ids::shim2, "Shimmer 2", { 0.0f, 1.0f }, 0.0f, pct);
    F (ids::shimTone, "Shimmer Tone", skewed (1000.0f, 16000.0f, 5000.0f), 6000.0f, hz);
    // vintage
    C (ids::vintType, "Vintage Type", vintTypeNames, 0);
    F (ids::age, "Age", { 0.0f, 1.0f }, 0.0f, pct);
    // natural
    C (ids::roomType, "Room Type", roomTypeNames, 0);
    F (ids::erLevel, "Early Level", { 0.0f, 1.0f }, 0.5f, pct);
    // space
    F (ids::gravity, "Gravity", { -1.0f, 1.0f }, 0.0f, signedPct);
    // convolution
    C (ids::irSelect, "IR", irNames, 0);
    F (ids::irStretch, "IR Stretch", skewed (0.5f, 2.0f, 1.0f), 1.0f, xmul);
    F (ids::irLength, "IR Length", { 0.05f, 1.0f }, 1.0f, pct);
    // reverse
    F (ids::swellTime, "Swell Time", skewed (100.0f, 4000.0f, 800.0f), 1000.0f, msTxt);
    B (ids::swellSync, "Swell Sync", false);
    C (ids::swellDiv, "Swell Division", swellDivNames, 3);
    F (ids::swellShape, "Swell Shape", { 0.0f, 1.0f }, 0.5f, pct);
    // wave 2 classic modes (appended so existing sessions and presets load unchanged)
    F (ids::character, "Character", { 0.0f, 1.0f }, 0.5f, pct);
    C (ids::springs, "Springs", springNames, 1);
    F (ids::springTension, "Spring Tension", { 0.0f, 1.0f }, 0.5f, pct);
    F (ids::springDrip, "Spring Drip", { 0.0f, 1.0f }, 0.5f, pct);
    C (ids::gateShape, "Gate Shape", gateShapeNames, 0);
    F (ids::gateTime, "Gate Time", skewed (50.0f, 1500.0f, 300.0f), 350.0f, msTxt);
    F (ids::gateThresh, "Gate Threshold", { -60.0f, 0.0f }, -30.0f, db);
    C (ids::digiType, "Digital Type", digiTypeNames, 0);
    F (ids::autoRise, "Swell Rise", skewed (20.0f, 4000.0f, 600.0f), 600.0f, msTxt);
    F (ids::autoSens, "Swell Sensitivity", { -60.0f, -6.0f }, -40.0f, db);
    F (ids::autoDry, "Dry Swell", { 0.0f, 1.0f }, 1.0f, pct);
    return l;
}

String getParamHelp (const String& id)
{
    struct H { const char* id; const char* text; };
    static const H table[] = {
        { ids::mode,      "Reverb engine. Top row: Shimmer, Vintage, Natural, Space, Convolution, Reverse. Bottom row, the classics: Plate, Room, Chamber, Spring, Gated, 80s Digital, Huge Space and Auto-Swell." },
        { ids::mix,       "Balance between your dry signal and the reverb. Use 100% on a send or return track." },
        { ids::decay,     "How long the tail lasts (time to fade 60 dB). Turn Freeze on for an endless tail." },
        { ids::size,      "Scales the delay lengths inside the reverb. Small is tight and fast, large is wide and slow. Moving it while audio plays glides like a tape machine." },
        { ids::predelay,  "Gap between the dry sound and the start of the reverb. 20 to 60 ms keeps vocals clear of the tail." },
        { ids::shim1,     "How much of the pitch-shifted signal is fed back into the reverb. Higher values build rising, glowing layers." },
        { ids::bloom,     "Fades the reverb in after every new note or phrase, from instant (0%) to about 4 seconds (100%), so the tail swells open behind the sound." },
        { ids::freeze,    "Holds whatever is in the reverb right now as an endless pad. New input is blocked while frozen." },
        { ids::diffusion, "How smooth and dense the reflections are. Lower is grainy and echoey, higher is silky." },
        { ids::modDepth,  "Amount of slow movement inside the reverb. It removes metallic ringing and adds chorus-like shimmer." },
        { ids::modRate,   "Speed of the internal movement." },
        { ids::hiDamp,    "Frequency above which the tail loses brightness as it decays. Lower is darker and more natural." },
        { ids::bassMult,  "Multiplies how long low frequencies ring compared with the rest. Below 1x tightens the low end, above 1x is warmer and boomier." },
        { ids::lowCut,    "Removes low frequencies from the reverb only, not your dry sound, to keep the mix clean." },
        { ids::highCut,   "Removes high frequencies from the reverb only." },
        { ids::duck,      "Lowers the reverb while the input (or Live's sidechain, if selected) is playing, then lets it bloom back in the gaps." },
        { ids::width,     "Stereo width of the reverb. 0% is mono, 100% is normal, 200% is extra wide." },
        { ids::output,    "Overall output level." },
        { ids::kill,      "Instantly kills the reverb tail (like a cut). Release to let new sound ring again." },
        { ids::pitch1,    "Interval of the first shimmer voice in semitones. +12 is an octave up, +7 is a fifth, -12 is an octave down." },
        { ids::pitch2,    "Interval of the second shimmer voice. Try +7 or +19 for open fifths." },
        { ids::shim2,     "Amount of the second shimmer voice." },
        { ids::shimTone,  "Low-pass for the shimmer voices. Lower values keep the shifted layers soft and warm." },
        { ids::vintType,  "Plate: bright and dense. Chamber: warm and boxy. Hall 70s: slow and dark. Hall 80s: huge and glossy." },
        { ids::age,       "Adds the grit of old digital hardware. In Vintage: lower sample rate, fewer bits and soft saturation. In 80s Digital: fewer converter bits (16 down to 9), for grainier tails." },
        { ids::roomType,  "Room, Studio, Hall or Church. Sets the pattern and scale of early reflections and the late tail." },
        { ids::erLevel,   "Level of the early reflections, the first echoes that tell your ear how big the space is." },
        { ids::gravity,   "Space and Huge Space. Positive: the tail collapses faster the longer it rings. Negative: the reverb blooms in after each sound." },
        { ids::irSelect,  "Chooses a built-in impulse response, or your own audio file via Load IR." },
        { ids::irStretch, "Makes a built-in impulse response longer or shorter in time." },
        { ids::irLength,  "Truncates the impulse response with a smooth fade. Saves CPU and tightens the tail." },
        { ids::swellTime, "Length of each reverse swell in milliseconds (when Sync is off)." },
        { ids::swellSync, "Locks the swell length to Live's tempo and transport position." },
        { ids::swellDiv,  "Swell length as a musical value when Sync is on." },
        { ids::swellShape,"0%: even level for the whole swell. 100%: starts silent and rushes up to the end." },
        { ids::character, "One knob per classic mode. Plate: dark steel to bright modern plate. Room: soft, absorbent walls to hard, reflective ones. Chamber: the colour of the tiled walls. Huge Space: how far the second, slower tail spreads behind the first." },
        { ids::springs,   "How many springs are in the tank. One is narrow and twangy, three is denser and wider." },
        { ids::springTension, "Tighter springs are shorter and brighter; slack springs give long, wobbly boings." },
        { ids::springDrip, "The classic surf drip: more makes transients splash and chirp through the springs." },
        { ids::gateShape, "Gate: the tail plays while you play and cuts after Gate Time. Nonlinear: a fixed, flat burst after each hit. Reverse: the burst rises and then cuts." },
        { ids::gateTime,  "How long the gate stays open after each hit. 200 to 400 ms is the classic 80s drum sound." },
        { ids::gateThresh,"Input level that opens the gate. Lower catches quieter hits." },
        { ids::digiType,  "Program of the 80s digital unit: Hall, Plate, Room, or Chorus Space with deep, random modulation." },
        { ids::autoRise,  "Auto-Swell: how long each new note takes to fade in, like a volume pedal." },
        { ids::autoSens,  "Auto-Swell: input level that counts as a new note. Lower is more sensitive." },
        { ids::autoDry,   "Auto-Swell: how much the dry signal swells too. 100% removes the attack completely, 0% swells only the reverb." },
    };
    for (const auto& h : table) if (id == h.id) return h.text;
    return {};
}
} // namespace bloom
