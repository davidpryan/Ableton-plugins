#include "Grooves.h"
#include <algorithm>
#include <cmath>

namespace lrd
{
const std::vector<Groove>& grooves()
{
    // Patterns are written one bar per 16 (or 12) characters. All lines in a groove are the same length.
    static const std::vector<Groove> g = {
        { "Off", "", 4, 4, {} },
        { "Straight Rock", "Rock", 4, 4, {
            { A_HAT_CLOSED, "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x." },
            { A_SNARE,      "....X.......X.......X.......X..." },
            { A_KICK,       "X.......X.X.....X.......X.X..x.." } } },
        { "Rock Open Hat", "Rock", 4, 4, {
            { A_HAT_CLOSED, "x.x.x.x.x.x.x...x.x.x.x.x.x.x..." },
            { A_HAT_OPEN,   "..............x...............x." },
            { A_SNARE,      "....X.......X.......X.......X..." },
            { A_KICK,       "X......xX.......X......xX.X....." } } },
        { "Bedroom Indie", "Indie", 4, 4, {
            { A_HAT_CLOSED, "x.o.x.o.x.o.x.o.x.o.x.o.x.o.x.x." },
            { A_SIDESTICK,  "....x.......x.......x.......x..." },
            { A_KICK,       "x.....x...x.....x.....x.x......." } } },
        { "Indie Ride Build", "Indie", 4, 4, {
            { A_RIDE,       "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x." },
            { A_SNARE,      "....X.......X..o....X.......X.o." },
            { A_KICK,       "X.....x.X.......X.....x.X.x....." },
            { A_CRASH,      "X..............................." } } },
        { "Slow Ballad", "Ballad", 4, 4, {
            { A_HAT_CLOSED, "x...x...x...x...x...x...x...x..." },
            { A_SNARE,      "........X...............X......." },
            { A_KICK,       "X.......................X.x....." } } },
        { "Ballad Ride", "Ballad", 4, 4, {
            { A_RIDE,       "x...x...x...x...x...x...x...x..." },
            { A_SIDESTICK,  "........x...............x......." },
            { A_KICK,       "X...........x...X..............." } } },
        { "Half-Time", "Rock", 4, 4, {
            { A_HAT_CLOSED, "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x." },
            { A_SNARE,      "........X...............X......." },
            { A_KICK,       "X.....x.......x.X.....x...x....." } } },
        { "Four on the Floor", "Dance", 4, 4, {
            { A_HAT_CLOSED, "..x...x...x...x...x...x...x...x." },
            { A_HAT_OPEN,   "................................" },
            { A_SNARE,      "....X.......X.......X.......X..." },
            { A_KICK,       "X...X...X...X...X...X...X...X..." } } },
        { "Disco Open Hats", "Dance", 4, 4, {
            { A_HAT_CLOSED, "x...x...x...x...x...x...x...x..." },
            { A_HAT_OPEN,   "..x...x...x...x...x...x...x...x." },
            { A_SNARE,      "....X.......X.......X.......X..." },
            { A_KICK,       "X...X...X...X...X...X...X...X..." } } },
        { "Backbeat Soul", "Soul", 4, 4, {
            { A_HAT_CLOSED, "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x." },
            { A_SNARE,      "....X..o....X.......X..o....X..o" },
            { A_KICK,       "X.......X.x.......x.X.......X..." } } },
        { "Funk 16ths", "Funk", 4, 4, {
            { A_HAT_CLOSED, "xoxoxoxoxoxoxoxoxoxoxoxoxoxoxoxo" },
            { A_SNARE,      "....X..o.o..X..o....X..o.o..X..." },
            { A_KICK,       "X.x.......x..x..X.x.......x....." } } },
        { "Boom Bap", "Hip-Hop", 4, 4, {
            { A_HAT_CLOSED, "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x." },
            { A_SNARE,      "....X.......X.......X.......X..." },
            { A_KICK,       "X.......X.X.......X...X.X......." } } },
        { "Garage Two-Step", "UK", 4, 4, {
            { A_HAT_CLOSED, "..x...x...x...x...x...x..xx...x." },
            { A_RIMSHOT,    "....x.......x.......x.......x..." },
            { A_KICK,       "X.......X.....x.X..........x...." } } },
        { "Broken Beat", "UK", 4, 4, {
            { A_HAT_CLOSED, "x.xxx.x.x.xxx.x.x.xxx.x.x.xx..x." },
            { A_SNARE,      "....X..o.....X..o...X..o..X....." },
            { A_KICK,       "X.........X...x...X.X......x...." } } },
        { "Breakbeat", "Break", 4, 4, {
            { A_RIDE,       "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x." },
            { A_SNARE,      "....X..o.o.oX..o....X..o.o..X..o" },
            { A_KICK,       "X.X.......XX......X.X........x.." } } },
        { "Floor Tom Tribal", "Cinematic", 4, 4, {
            { A_TOM3,       "X..x..x.X..x..x.X..x..x.X..x.xx." },
            { A_TOM2,       "......x.......x.......x.....x..." },
            { A_KICK,       "X.......X.......X.......X......." },
            { A_SNARE,      "....o.......o.......o.......X..." } } },
        { "Dream Pop Wash", "Dream Pop", 4, 4, {
            { A_CRASH,      "X...............x..............." },
            { A_RIDE,       "....x.......x.......x.......x..." },
            { A_SNARE,      "........X...............X......." },
            { A_KICK,       "X.....x.......x.X.....x........." } } },
        { "Punk Eighths", "Punk", 4, 4, {
            { A_HAT_OPEN,   "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x." },
            { A_SNARE,      "....X.......X.......X.......X..." },
            { A_KICK,       "X.x.X.x.X.x.X.x.X.x.X.x.X.x.X.x." } } },
        { "Shuffle", "Blues", 4, 3, {
            { A_HAT_CLOSED, "x.xx.xx.xx.xx.xx.xx.xx.x" },
            { A_SNARE,      "...X.....X.....X.....X.." },
            { A_KICK,       "X.....X..x..X.....X....." } } },
        { "Half-Time Shuffle", "Shuffle", 4, 3, {
            { A_HAT_CLOSED, "x.xx.xx.xx.xx.xx.xx.xx.x" },
            { A_SNARE,      ".o..o.X.o..o.o..o.X.o.oo" },
            { A_KICK,       "X........x..X.......x..." } } },
        { "Jazz Ride", "Jazz", 4, 3, {
            { A_RIDE,       "x..x.xx..x.xx..x.xx..x.x" },
            { A_HAT_PEDAL,  "...x.....x.....x.....x.." },
            { A_SNARE,      "..o.....o.......o.....o." },
            { A_KICK,       "o..o..o..o..o..o..o..o.." } } },
        { "6/8 Ballad", "Ballad", 3, 4, {
            { A_HAT_CLOSED, "x.x.x.x.x.x.x.x.x.x.x.x." },
            { A_SNARE,      "......X...........X....." },
            { A_KICK,       "X...........X.......x..." } } },
        { "Waltz", "Folk", 3, 4, {
            { A_HAT_CLOSED, "....x...x.......x...x..." },
            { A_SNARE,      "....x...x.......x...x..." },
            { A_KICK,       "X...........X..........." } } },
        { "Bossa", "Latin", 4, 4, {
            { A_HAT_CLOSED, "x.x.x.x.x.x.x.x.x.x.x.x.x.x.x.x." },
            { A_SIDESTICK,  "x..x..x...x..x..x..x...x..x..x.." },
            { A_KICK,       "X..xX..xX..xX..xX..xX..xX..xX..x" } } },
        { "Fill: Tom Run", "Fill", 4, 4, {
            { A_SNARE,      "X.x.x.x........." },
            { A_TOM1,       "........X.x....." },
            { A_TOM2,       "..........x.x..." },
            { A_TOM3,       "............x.X." },
            { A_KICK,       "X...........x..." } } },
        { "Fill: Snare Roll", "Fill", 4, 4, {
            { A_SNARE,      "o.o.x.x.xxxxXXXX" },
            { A_KICK,       "X.......X......." } } },
        { "Fill: Crash Out", "Fill", 4, 4, {
            { A_CRASH,      "X..............." },
            { A_KICK,       "X..............." },
            { A_SNARE,      "........X.XxXXX." },
            { A_TOM3,       "..............X." } } },
    };
    return g;
}

const std::vector<std::string>& grooveNames()
{
    static const std::vector<std::string> n = []
    {
        std::vector<std::string> v;
        for (const auto& g : grooves()) v.push_back(g.name);
        return v;
    }();
    return n;
}

float grooveVelocity(char c)
{
    switch (c)
    {
        case 'o': return 0.32f;
        case 'x': return 0.78f;
        case 'X': return 1.0f;
        default: return 0.0f;
    }
}

std::vector<GrooveNote> grooveNotes(const Groove& g, int bars, float swing, float velScale)
{
    std::vector<GrooveNote> out;
    const int steps = g.numSteps();
    if (steps == 0) return out;
    const double stepLen = 1.0 / g.stepsPerBeat;
    const double barBeats = g.beatsPerBar;
    const double total = std::max((double) bars * barBeats, g.lengthBeats());
    const int reps = (int) std::ceil(total / g.lengthBeats() - 1.0e-9);
    for (int r = 0; r < reps; ++r)
        for (const auto& line : g.lines)
            for (int s = 0; s < steps; ++s)
            {
                const float v = grooveVelocity(line.pattern[(size_t) s]);
                if (v <= 0.0f) continue;
                double beat = r * g.lengthBeats() + s * stepLen;
                if (g.stepsPerBeat == 4 && (s & 1)) beat += swing * stepLen / 3.0;
                if (beat >= total) continue;
                out.push_back({ beat, noteForArt(line.art), std::min(1.0f, v * velScale) });
            }
    return out;
}
} // namespace lrd
