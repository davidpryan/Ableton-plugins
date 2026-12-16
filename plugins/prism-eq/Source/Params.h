#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "DSP/EngineTypes.h"
#include "DSP/SmartEq.h"

namespace params
{
inline juce::String bid (int band /*0-based*/, const char* suffix) { return "b" + juce::String (band + 1) + "_" + suffix; }
inline juce::String sid (int i) { return "sp_b" + juce::String (i + 1); }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

// Cached raw pointers (std::atomic<float>) for lock-free access on the audio thread.
struct Cache
{
    struct Band { std::atomic<float> *on, *type, *freq, *gain, *q, *slope, *place, *dyn, *thr, *range, *atk, *rel, *below, *autoThr, *sc; } band[prism::kBands];
    std::atomic<float> *out, *scale, *phase, *autogain, *solo, *bypass;
    std::atomic<float> *smOn, *smProfile, *smGenre, *smAmount, *smGroup, *smUnmask, *grp, *prio;
    std::atomic<float> *mtOn, *mtAmount, *mtSmooth;
    std::atomic<float> *spOn, *spAmount, *spDepth, *spThr, *spRange, *spAtk, *spRel, *spHp, *spLp, *spTarget, *spScMode;
    std::atomic<float>* spBand[prism::kSpacerBands];
    void bind (juce::AudioProcessorValueTreeState& s);
};

// Fills everything except the smart / match bank gains (owned by the processor).
void fillEngineParams (const Cache& c, prism::EngineParams& p);
} // namespace params
