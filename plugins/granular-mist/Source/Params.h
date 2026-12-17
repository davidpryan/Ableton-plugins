#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/MistEngine.h"

// Parameter IDs are part of the saved-state contract: NEVER rename or remove after release.
namespace mist::ids
{
    // --- first 8 get the first slots in Live's Configure / Push ---
    inline constexpr const char* mode       = "mode";
    inline constexpr const char* mix        = "mix";
    inline constexpr const char* freeze     = "freeze";
    inline constexpr const char* macroX     = "macroX";
    inline constexpr const char* macroY     = "macroY";
    inline constexpr const char* grainSize  = "grainSize";
    inline constexpr const char* density    = "density";
    inline constexpr const char* pitch      = "pitch";
    // --- morph ---
    inline constexpr const char* morphOn    = "morphOn";
    // --- global / output strip ---
    inline constexpr const char* inputDb    = "inputDb";
    inline constexpr const char* outputDb   = "outputDb";
    inline constexpr const char* width      = "width";
    inline constexpr const char* lowCut     = "lowCut";
    inline constexpr const char* highCut    = "highCut";
    inline constexpr const char* reverb     = "reverb";
    inline constexpr const char* reverbSize = "reverbSize";
    inline constexpr const char* reverbDecay= "reverbDecay";
    inline constexpr const char* duck       = "duck";
    // --- cloud ---
    inline constexpr const char* source     = "source";
    inline constexpr const char* densitySync= "densitySync";
    inline constexpr const char* densityDiv = "densityDiv";
    inline constexpr const char* position   = "position";
    inline constexpr const char* spray      = "spray";
    inline constexpr const char* pitchScatter = "pitchScatter";
    inline constexpr const char* pitchQuant = "pitchQuant";
    inline constexpr const char* reverseProb= "reverseProb";
    inline constexpr const char* window     = "window";
    inline constexpr const char* spread     = "spread";
    inline constexpr const char* scan       = "scan";
    inline constexpr const char* feedback   = "feedback";
    inline constexpr const char* jitter     = "jitter";
    inline constexpr const char* grainFilter= "grainFilter";
    inline constexpr const char* grainCutoff= "grainCutoff";
    inline constexpr const char* grainFilterRand = "grainFilterRand";
    inline constexpr const char* grainRes   = "grainRes";
    inline constexpr const char* grainDrive = "grainDrive";
    inline constexpr const char* grainDetune= "grainDetune";
    // --- echo ---
    inline constexpr const char* echoTime   = "echoTime";
    inline constexpr const char* echoSync   = "echoSync";
    inline constexpr const char* echoDiv    = "echoDiv";
    inline constexpr const char* splice     = "splice";
    inline constexpr const char* echoPitch  = "echoPitch";
    inline constexpr const char* echoReverse= "echoReverse";
    inline constexpr const char* recycle    = "recycle";
    inline constexpr const char* echoTone   = "echoTone";
    inline constexpr const char* echoSpread = "echoSpread";
    inline constexpr const char* echoJitter = "echoJitter";
    inline constexpr const char* echoDrift  = "echoDrift";
    inline constexpr const char* echoPitch2 = "echoPitch2";
    inline constexpr const char* echoPitch2Mix = "echoPitch2Mix";
    // --- spectral ---
    inline constexpr const char* blur       = "blur";
    inline constexpr const char* specShift  = "specShift";
    inline constexpr const char* resonance  = "resonance";
    inline constexpr const char* resRoot    = "resRoot";
    inline constexpr const char* resChord   = "resChord";
    inline constexpr const char* resSharpness = "resSharpness";
    inline constexpr const char* tilt       = "tilt";
    inline constexpr const char* freezeFade = "freezeFade";
    inline constexpr const char* drift      = "drift";
    inline constexpr const char* specGate   = "specGate";
    // --- 1.1: spectral bin FX ---
    inline constexpr const char* binFx      = "binFx";
    inline constexpr const char* binMix     = "binMix";
    inline constexpr const char* binChar    = "binChar";
    inline constexpr const char* binMotion  = "binMotion";
    inline constexpr const char* binFeedback= "binFeedback";
    // --- 1.1: spectral sampler ---
    inline constexpr const char* spCapture  = "spCapture";
    inline constexpr const char* spSource   = "spSource";
    inline constexpr const char* spPlay     = "spPlay";
    inline constexpr const char* spSpeed    = "spSpeed";
    inline constexpr const char* spStart    = "spStart";
    inline constexpr const char* spLength   = "spLength";
    inline constexpr const char* spScatter  = "spScatter";
    inline constexpr const char* spCross    = "spCross";
    // --- 1.1: fragment sequencer (Cloud) ---
    inline constexpr const char* fragOn     = "fragOn";
    inline constexpr const char* fragSteps  = "fragSteps";
    inline constexpr const char* fragDiv    = "fragDiv";
    inline constexpr const char* fragOrder  = "fragOrder";
    inline constexpr const char* fragSlices = "fragSlices";
    inline constexpr const char* fragRange  = "fragRange";
    inline constexpr const char* fragPitch  = "fragPitch";
    inline constexpr const char* fragPitchDepth = "fragPitchDepth";
    inline constexpr const char* fragProb   = "fragProb";
    inline constexpr const char* fragGate   = "fragGate";
    inline constexpr const char* fragSwing  = "fragSwing";
}

namespace mist
{
    enum class Kind { Float, Choice, Bool, Int };
    enum class Unit { None, Pct, PctWide, SignedPct, Ms, Sec, Hz, Db, St, SignedSt, Cents, PerSec, Mult, Note, Count };

    /** One host-visible parameter. Table-driven: layout, processor read-out and UI all derive from this. */
    struct ParamDef
    {
        Kind kind = Kind::Float;
        const char* id = "";
        const char* name = "";
        Unit unit = Unit::None;
        float lo = 0, hi = 1, centre = 0, step = 0, def = 0;     // float/int range; centre > 0 sets a skew
        juce::StringArray choices;                                // choice params
        float MistParams::* f = nullptr;                          // engine field (null for extra params)
        int   MistParams::* i = nullptr;
        bool  MistParams::* b = nullptr;
        bool morphable = false;                                   // float params taking part in the XY morph
    };

    constexpr int kMaxDefs = 128;
    const std::vector<ParamDef>& paramDefs();
    int defIndex (const juce::String& id);          // -1 if unknown

    juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    juce::String formatValue (Unit u, float v);
    float parseValue (Unit u, const juce::String& text, float fallback);

    /** One-line help shown when hovering a control. Empty string if unknown. */
    juce::String getParamHelp (const juce::String& paramID);

    /** Semitone offsets for the resonator chord names (Single, Octave, ...). */
    const std::vector<int>& chordIntervals (int chord);

    inline const juce::StringArray modeNames { "Cloud", "Echo", "Spectral" };
}
