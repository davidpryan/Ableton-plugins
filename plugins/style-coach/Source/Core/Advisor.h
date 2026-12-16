// Rule-based mix advisor: turns measurements + a target into plain-English tips with Ableton steps.
// Works offline with no account; the optional AI chat builds on the same numbers.
#pragma once
#include "Targets.h"
#include <string>
#include <vector>

namespace sc
{
enum class Stage { Mix = 0, Master = 1 };

struct AdvisorInput
{
    Snapshot mix;
    Target target;
    Stage stage = Stage::Mix;
    double loudnessGoal = -14.0;           // LUFS for the master stage
    bool hasReference = false;
    Snapshot reference;
    std::string referenceName;
};

struct Tip
{
    enum Severity { Info = 0, Minor = 1, Important = 2, Critical = 3 };
    int severity = Info;
    std::string area;      // Loudness, Peaks, Tone, Low end, Width, Dynamics, Reference
    std::string title;     // one line, what's wrong
    std::string why;       // why it matters, in plain English
    std::string how;       // what to do in Ableton Live
    double weight = 0;     // for sorting within a severity (bigger = more off)
};

struct Scores
{
    double tone = 0, loudness = 0, dynamics = 0, width = 0;   // 0..100, 100 = on target
    double overall() const { return (tone + loudness + dynamics + width) / 4.0; }
};

/** All tips, most important first. */
std::vector<Tip> advise (const AdvisorInput& in);

/** The "What's wrong with my mix?" answer: the top few tips that need action. */
std::vector<Tip> topTips (const AdvisorInput& in, int count = 3);

Scores score (const AdvisorInput& in);

const char* severityName (int s);

/** Which named problem region a third-octave band falls in (e.g. "mud", "harshness"). */
std::string regionName (int band, bool tooMuch);
}
