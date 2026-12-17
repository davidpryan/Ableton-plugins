#pragma once
// Parameter table. IDs are part of the saved-state contract: never rename or remove after release.
#include <juce_audio_processors/juce_audio_processors.h>

namespace sc
{
enum ParamIndex
{
    pMonitor, pRefSlot, pLevelMatch, pRefTrim, pLoop, pFollow, pTarget, pCompareTo, pStage, pGoal,
    pWindow, pListen, pResetOnPlay, pBypass, pTemplate, kNumParams
};

enum Kind { kFloat, kBool, kChoice };

struct ParamDef
{
    const char* id; const char* name; Kind kind;
    float min, max, def; const char* unit; const char* choices;
};

// Target choices must match builtInTargets() order, plus "Custom" at the end.
inline const ParamDef kParamDefs[kNumParams] = {
    { "monitor",    "Monitor",          kChoice, 0, 1, 0, "", "Your Mix|Reference" },
    { "refSlot",    "Reference Slot",   kChoice, 0, 3, 0, "", "A|B|C|D" },
    { "levelMatch", "Level Match",      kBool,   0, 1, 1, "", "" },
    { "refTrim",    "Reference Trim",   kFloat, -12, 12, 0, " dB", "" },
    { "loop",       "Loop Region",      kBool,   0, 1, 1, "", "" },
    { "follow",     "Follow Transport", kBool,   0, 1, 0, "", "" },
    { "target",     "Target",           kChoice, 0, 14, 0, "",
      "Pop|Hip-Hop / Trap|EDM / Dance|Rock|Indie / Bedroom Pop|Lo-fi / Chill|Ambient / Cinematic|Acoustic / Singer-Songwriter|"
      "R&B / Neo-Soul|Dream Pop (Purity Ring style)|Night Garage (Burial style)|Art Pop (Grimes style)|"
      "Intimate Indie (Samia style)|Vocal Haze (Oxis style)|Custom (from references)" },
    { "compareTo",  "Compare To",       kChoice, 0, 1, 0, "", "Target|Reference" },
    { "stage",      "Stage",            kChoice, 0, 1, 0, "", "Mixing|Mastering" },
    { "goal",       "Loudness Goal",    kChoice, 0, 5, 0, "",
      "Style default|Streaming -14 LUFS|Apple Music -16 LUFS|Loud -9 LUFS|Club -7 LUFS|Broadcast -23 LUFS" },
    { "window",     "Analysis Window",  kChoice, 0, 1, 0, "", "Long-term|Last 10 s" },
    { "listen",     "Listen",           kChoice, 0, 5, 0, "", "Stereo|Mono|Side|Lows < 150 Hz|Mids|Highs > 4 kHz" },
    { "resetOnPlay","Reset On Play",    kBool,   0, 1, 0, "", "" },
    { "bypass",     "Bypass",           kBool,   0, 1, 0, "", "" },
    { "template",   "Genre Template",   kChoice, 0, 10, 0, "",
      "Follow target|Off|Pop|Hip-Hop / Trap|EDM / Dance|Rock|Lo-fi / Chill|Ambient / Cinematic|Singer-Songwriter|R&B / Neo-Soul|House / Techno" },
};

inline int indexOfId (const juce::String& id)
{
    for (int i = 0; i < kNumParams; ++i) if (id == kParamDefs[i].id) return i;
    return -1;
}

inline double goalLufs (int goalChoice, double styleDefault)
{
    switch (goalChoice)
    {
        case 1: return -14.0;
        case 2: return -16.0;
        case 3: return -9.0;
        case 4: return -7.0;
        case 5: return -23.0;
        default: return styleDefault;
    }
}

inline juce::AudioProcessorValueTreeState::ParameterLayout createLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& d : kParamDefs)
    {
        const juce::ParameterID pid { d.id, 1 };
        if (d.kind == kFloat)
            layout.add (std::make_unique<juce::AudioParameterFloat> (pid, d.name, juce::NormalisableRange<float> (d.min, d.max, 0.1f), d.def,
                                                                      juce::AudioParameterFloatAttributes().withLabel (juce::String (d.unit).trim())));
        else if (d.kind == kBool)
            layout.add (std::make_unique<juce::AudioParameterBool> (pid, d.name, d.def > 0.5f));
        else
            layout.add (std::make_unique<juce::AudioParameterChoice> (pid, d.name, juce::StringArray::fromTokens (d.choices, "|", ""), (int) d.def));
    }
    return layout;
}
}
