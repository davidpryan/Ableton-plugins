// The assistant: compares what Learn heard with a target (a genre profile or a reference track) and
// proposes settings for every module, with a plain-English note for each move. In Mix mode it first
// recognises the kind of track and works toward that instrument's typical balance instead.
//
// There is no trained model here: it is transparent target-curve maths, so every suggestion can be
// explained (and the notes do explain them).
#pragma once
#include <string>
#include <utility>
#include <vector>
#include "Analysis.h"
#include "Params.h"

namespace mma
{
struct TargetProfile
{
    std::string name;
    float tonalDb[kThirdOctBands] {}; // relative balance; only the shape matters
    float lufs = -14;
    float width[4] { 0.05f, 0.25f, 0.4f, 0.5f };
    float plr = 10;                   // peak-to-loudness ratio of a typical master in this style
    int limiterStyle = 0;
};

enum TrackType { T_FullMix, T_Vocal, T_Bass, T_Kick, T_Drums, T_ElectricGuitar, T_AcousticGuitar, T_Keys, T_Synth, T_Pad, kNumTrackTypes };
const char* trackTypeName(int t);

struct Suggestion
{
    std::vector<std::pair<int, float>> values; // parameter index, real value
    std::vector<std::string> notes;
    std::string headline;
    int trackType = T_FullMix;
    float confidence = 0;
};

// genre: index into genreNames(); the last entry (Reference) needs ref.valid
TargetProfile genreTarget(int genre, const LearnStats* ref);
// instrument curve for Mix mode
TargetProfile instrumentTarget(int trackType);
// classify a learned track; returns the type and fills confidence (0..1)
int detectTrackType(const LearnStats& s, float& confidence);

// current: the plug-in's present parameter values (indexed like paramDefs()); the suggestion only
// overrides what it has an opinion about.
Suggestion suggest(const LearnStats& heard, const std::vector<float>& current, const LearnStats* reference);
} // namespace mma
