// Built-in groove library: short MIDI patterns the plug-in can play in sync with the host
// or export as a MIDI file. Pure C++.
#pragma once
#include <string>
#include <vector>
#include "Params.h"

namespace lrd
{
struct GrooveLine
{
    int art;              // articulation (Art enum)
    std::string pattern;  // one char per step: '.' rest, 'o' ghost, 'x' hit, 'X' accent
};

struct Groove
{
    std::string name;
    std::string style;
    int beatsPerBar = 4;  // quarter notes per bar
    int stepsPerBeat = 4; // 4 = 16ths, 3 = triplet 8ths
    std::vector<GrooveLine> lines;

    int numSteps() const { return lines.empty() ? 0 : (int) lines.front().pattern.size(); }
    double lengthBeats() const { return (double) numSteps() / (double) stepsPerBeat; }
};

const std::vector<Groove>& grooves();
float grooveVelocity(char c); // 0 = rest

struct GrooveNote { double beat; int note; float velocity; };
// Every note in the groove, repeated over `bars` bars (at least one full pattern), with swing applied.
std::vector<GrooveNote> grooveNotes(const Groove& g, int bars, float swing, float velScale);
} // namespace lrd
