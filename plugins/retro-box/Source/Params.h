#pragma once
// Retro Box - parameter contract. PARAMETER IDs MUST NEVER CHANGE AFTER RELEASE.
// Real (denormalised) values are used everywhere (presets, DSP). Choice params are index floats; bools are 0/1.
#include <juce_audio_processors/juce_audio_processors.h>

namespace rb
{
enum class PType { Float, Bool, Choice };

struct ParamDef
{
    const char* id;
    const char* name;
    const char* module;      // "Master","Noise","Wobble","Distort","Digital","Space","Magnetic","Flux","VHS"
    PType type;
    float min, max, def;
    float centre;            // skew midpoint for Float (<=0 = linear)
    const char* unit;        // e.g. "%", " dB", " Hz", " ms", ""
    const char* choices;     // '|' separated for Choice
    const char* tip;         // plain-English help shown as tooltip
};

// Order matters: the first 8 are the slots Live's Configure mode / Push bind first.
inline const std::vector<ParamDef>& paramDefs()
{
    static const std::vector<ParamDef> d = {
    // ---- first 8: most important ----
    {"mix",        "Mix",          "Master", PType::Float, 0,100,100, 0,   "%",  "", "Dry/wet balance. 100% is fully processed. Latency-compensated, so dry and wet stay aligned."},
    {"noiseLevel", "Noise Level",  "Noise",  PType::Float,-60,0,-40,  -30, " dB","", "How loud the noise bed is. Fully down (-60) turns it off."},
    {"wobWow",     "Wow",          "Wobble", PType::Float, 0,100,25,  0,   "%",  "", "Slow tape/turntable pitch drift. Higher = seasick."},
    {"disDrive",   "Drive",        "Distort",PType::Float, 0,100,20,  0,   "%",  "", "Amount of saturation. Low is warmth, high is crunch."},
    {"digBits",    "Bit Depth",    "Digital",PType::Float, 4,16,12,   0,   " bit","", "Quantisation depth. 16 is clean, 8 is crunchy, 4 is destroyed."},
    {"spcMix",     "Space Mix",    "Space",  PType::Float, 0,100,15,  0,   "%",  "", "How much small-room ambience is blended in."},
    {"magGlue",    "Glue",         "Magnetic",PType::Float,0,100,30,  0,   "%",  "", "Gentle tape-style compression that squeezes everything together."},
    {"outGain",    "Output",       "Master", PType::Float,-24,12,0,   0,   " dB","", "Output level trim."},
    // ---- master ----
    {"inGain",     "Input",        "Master", PType::Float,-24,12,0,   0,   " dB","", "Input level trim, before any processing."},
    {"magnitude",  "Magnitude",    "Master", PType::Float, 0,100,100, 0,   "%",  "", "Macro that scales how hard every module hits at once. Automate it for build-ups and drops."},
    {"simple",     "Simple View",  "Master", PType::Bool,  0,1,0,     0,   "",   "", "Switch between the full six-module view and the five-knob Simple view."},
    // ---- noise ----
    {"noiseOn",    "Noise On",     "Noise",  PType::Bool,  0,1,1,     0,   "",   "", "Turn the noise module on or off."},
    {"noiseType",  "Noise Type",   "Noise",  PType::Choice,0,5,0,     0,   "",   "Vinyl|Rain|Tape Hiss|Street|Static|Hum", "Which noise bed to play. All are generated live, so nothing loops."},
    {"noiseDensity","Density",     "Noise",  PType::Float, 0,100,50,  0,   "%",  "", "How busy the noise is: crackle count, raindrop count, or hiss thickness."},
    {"noiseTone",  "Tone",         "Noise",  PType::Float,-100,100,0, 0,   "",   "", "Tilt EQ on the noise. Negative is darker, positive is brighter."},
    {"noiseWidth", "Width",        "Noise",  PType::Float, 0,100,70,  0,   "%",  "", "Stereo width of the noise bed. 0 is mono."},
    {"noiseFollow","Follow Input", "Noise",  PType::Float, 0,100,0,   0,   "%",  "", "Noise swells with your signal instead of sitting constantly underneath."},
    {"noiseDuck",  "Duck",         "Noise",  PType::Float, 0,100,0,   0,   "%",  "", "How far the noise dips when the key signal (kick) hits."},
    {"noiseDuckThresh","Duck Threshold","Noise",PType::Float,-60,0,-24,0,  " dB","", "Key level that starts the ducking."},
    {"noiseDuckRelease","Duck Release","Noise",PType::Float,20,2000,250,300," ms","", "How quickly the noise comes back after a duck."},
    {"noiseDuckSrc","Duck Source", "Noise",  PType::Choice,0,1,0,     0,   "",   "Input|Sidechain", "Key the ducker from the plug-in input or from Live's sidechain selector."},
    // ---- wobble ----
    {"wobOn",      "Wobble On",    "Wobble", PType::Bool,  0,1,1,     0,   "",   "", "Turn the wobble module on or off."},
    {"wobFlutter", "Flutter",      "Wobble", PType::Float, 0,100,20,  0,   "%",  "", "Fast, shallow pitch ripple like a worn capstan."},
    {"wobRate",    "Wow Rate",     "Wobble", PType::Float, 0.1f,3,0.6f,0.6f," Hz","", "Speed of the slow wow drift."},
    {"wobFlutterRate","Flutter Rate","Wobble",PType::Float,3,15,9,    0,   " Hz","", "Speed of the fast flutter."},
    {"wobDrift",   "Drift",        "Wobble", PType::Float, 0,100,30,  0,   "%",  "", "Random wandering added to the wobble so it never repeats."},
    {"wobStereo",  "Stereo",       "Wobble", PType::Float, 0,100,30,  0,   "%",  "", "Offsets left and right wobble for a wider, more unstable image."},
    // ---- distort ----
    {"disOn",      "Distort On",   "Distort",PType::Bool,  0,1,1,     0,   "",   "", "Turn the distortion module on or off."},
    {"disType",    "Distort Type", "Distort",PType::Choice,0,3,0,     0,   "",   "Tape|Tube|Transistor|Fold", "Tape is soft and round, Tube is warm and even, Transistor is hard and edgy, Fold wraps the wave for metallic grit."},
    {"disTone",    "Tone",         "Distort",PType::Float,-100,100,0, 0,   "",   "", "Tilt EQ after the distortion. Negative is darker, positive is brighter."},
    {"disBias",    "Bias",         "Distort",PType::Float, 0,100,0,   0,   "%",  "", "Pushes the wave off-centre for even harmonics and a fuzzier, gated feel."},
    // ---- digital ----
    {"digOn",      "Digital On",   "Digital",PType::Bool,  0,1,1,     0,   "",   "", "Turn the digital degrade module on or off."},
    {"digRate",    "Sample Rate",  "Digital",PType::Float,1000,48000,48000,8000," Hz","", "Sample-rate reduction. Lower values add aliasing, like a cheap sampler. 48000 is off."},
    {"digJitter",  "Jitter",       "Digital",PType::Float, 0,100,0,   0,   "%",  "", "Randomises the sampling clock for a gritty, unstable digital sound."},
    {"digDither",  "Dither",       "Digital",PType::Float, 0,100,0,   0,   "%",  "", "Adds noise before quantising, which smooths the crush into hiss."},
    {"digMode",    "Rate Mode",    "Digital",PType::Choice,0,1,0,     0,   "",   "Hold|Smooth", "Hold gives hard aliasing. Smooth interpolates for a softer, dull crush."},
    // ---- space ----
    {"spcOn",      "Space On",     "Space",  PType::Bool,  0,1,1,     0,   "",   "", "Turn the space module on or off."},
    {"spcType",    "Space Type",   "Space",  PType::Choice,0,3,0,     0,   "",   "Room|Hall|Plate|Echo", "Room is small and close, Hall is large and slow, Plate is bright and dense, Echo is a dark tape slapback."},
    {"spcSize",    "Size",         "Space",  PType::Float, 0,100,50,  0,   "%",  "", "Physical size of the space."},
    {"spcDecay",   "Decay",        "Space",  PType::Float, 0,100,40,  0,   "%",  "", "How long the tail rings."},
    {"spcDamp",    "Damping",      "Space",  PType::Float, 0,100,50,  0,   "%",  "", "Darkens the tail over time. Higher = duller, more lo-fi."},
    {"spcPreDelay","Pre-delay",    "Space",  PType::Float, 0,200,10,  50,  " ms","", "Gap before the space starts."},
    // ---- magnetic ----
    {"magOn",      "Magnetic On",  "Magnetic",PType::Bool, 0,1,1,     0,   "",   "", "Turn the magnetic tape module on or off."},
    {"magSat",     "Tape Sat",     "Magnetic",PType::Float,0,100,20,  0,   "%",  "", "Soft tape-style compression of peaks."},
    {"magBump",    "Head Bump",    "Magnetic",PType::Float,0,100,30,  0,   "%",  "", "Low-end bump around 60 Hz like a tape head."},
    {"magDull",    "Dullness",     "Magnetic",PType::Float,0,100,20,  0,   "%",  "", "High-frequency loss from worn tape. Higher = darker."},
    {"magDropout", "Dropouts",     "Magnetic",PType::Float,0,100,0,   0,   "%",  "", "Random brief level dips and treble loss, like damaged tape."},
    // ---- flux ----
    {"fluxAmount", "Flux",         "Flux",   PType::Float, 0,100,0,   0,   "%",  "", "Randomly drifts the other modules over time so the sound is never static."},
    {"fluxRate",   "Flux Rate",    "Flux",   PType::Float, 0.02f,2,0.2f,0.3f," Hz","", "How fast Flux changes."},
    // ---- simple (VHS-style) view: five macro knobs layered on the engine ----
    {"vhsLullaby", "Lullaby",      "VHS",    PType::Float, 0,100,0,   0,   "%",  "", "Simple view: adds slow wobble and softens the highs."},
    {"vhsSleep",   "Sleep",        "VHS",    PType::Float, 0,100,0,   0,   "%",  "", "Simple view: darkens and compresses everything, like fading out."},
    {"vhsStatic",  "Static",       "VHS",    PType::Float, 0,100,0,   0,   "%",  "", "Simple view: adds tape hiss and crackle."},
    {"vhsCrush",   "Crush",        "VHS",    PType::Float, 0,100,0,   0,   "%",  "", "Simple view: bit and sample-rate crush."},
    {"vhsGlow",    "Glow",         "VHS",    PType::Float, 0,100,0,   0,   "%",  "", "Simple view: a soft bloom of dark reverb."},
    };
    return d;
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& p : paramDefs())
    {
        const ParameterID pid { p.id, 1 };
        if (p.type == PType::Bool)
            layout.add(std::make_unique<AudioParameterBool>(pid, p.name, p.def > 0.5f));
        else if (p.type == PType::Choice)
        {
            StringArray s; s.addTokens(p.choices, "|", "");
            layout.add(std::make_unique<AudioParameterChoice>(pid, p.name, s, (int) p.def));
        }
        else
        {
            NormalisableRange<float> r(p.min, p.max, 0.01f);
            if (p.centre > 0) r.setSkewForCentre(p.centre);
            const String unit = String(p.unit).trim();
            layout.add(std::make_unique<AudioParameterFloat>(pid, p.name, r, p.def,
                AudioParameterFloatAttributes().withLabel(unit)));
        }
    }
    return layout;
}
} // namespace rb
